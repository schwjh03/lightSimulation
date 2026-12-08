#ifdef _WIN32
#include "../src/native_windows.hpp"
#endif
#include "education_checks.hpp"
#include "../src/education_windows.hpp"
#include "raymath.h"
#include <cmath>
#include <fstream>
#include <set>
#include <stdexcept>
#include <sstream>
#include <chrono>

namespace lightlab {
int runEducationChecks(App&, RenderTexture2D texture) {
    std::ofstream report("education-checks.txt");
    int count = 0;
    auto check = [&](bool condition, const char* label) {
        report << (condition ? "PASS " : "FAIL ") << label << '\n';
        ++count;
        if (!condition)
            throw std::runtime_error(label);
    };
    auto root = std::filesystem::temp_directory_path() /
                ("lightlab-education-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directories(root);
    try {
        App a(true);
        a.ui.load();

        struct Fonts {
            Ui& ui;

            ~Fonts() { ui.unload(); }
        } fonts{a.ui};

        a.choosePreset(Preset::Blank);
        a.ensureSurfaceIds();
        auto id = a.scene.lasers[0].id;
        a.duplicateSelection();
        check(a.scene.lasers.size() == 2 && a.scene.lasers[0].id == id && a.scene.lasers[1].id != id,
              "duplicate laser has independent identity");
        check(a.scene.lasers[1].position.x != a.scene.lasers[0].position.x, "duplicate is offset from original");
        a.undo();
        check(a.scene.lasers.size() == 1, "undo duplicate");
        a.redo();
        check(a.scene.lasers.size() == 2, "redo duplicate");
        auto duplicatedId = a.scene.lasers[1].id;
        a.undo();
        a.selected = -2;
        a.selectedLaser = 0;
        a.duplicateSelection();
        check(a.scene.lasers[1].id != duplicatedId, "fresh duplicate after undo gets a new identity");
        a.redo();
        check(a.scene.lasers.size() == 2, "new edit clears redo branch");
        a.selected = -2;
        a.selectedLaser = 1;
        a.eraseSelection();
        a.undo();
        a.redo();
        check(a.scene.lasers.size() == 1, "delete supports undo and redo");
        a.choosePreset(Preset::Dispersion);
        a.selected = -3;
        a.selectedPrism = 0;
        auto prismId = a.scene.prisms[0].id;
        a.duplicateSelection();
        check(a.scene.prisms.size() == 2 && a.scene.prisms[1].id != prismId,
              "duplicate glass object has independent identity");
        a.selected = 0;
        a.duplicateSelection();
        check(a.scene.surfaces.size() == 2, "duplicate detector or surface");
        a.scene.lasers.resize(maxLasers);
        a.selected = -2;
        a.selectedLaser = 0;
        a.duplicateSelection();
        check(a.scene.lasers.size() == maxLasers, "duplicate honors source capacity");

        Emitter source;
        source.wavelength = 505;
        auto spectrum = sourceSpectrum(source);
        check(spectrum.size() == 1 && spectrum[0].wavelength == 505 && spectrum[0].weight == 1,
              "custom wavelength is a single physical band");
        source.wavelength = 0;
        source.colorIndex = 5;
        check(sourceSpectrum(source).size() == 15, "white preset remains a sampled spectrum");
        Scene s = makeScene(Preset::Dispersion);
        s.lasers[0].wavelength = 505;
        s.measurements = {{MeasureKind::Ruler, {100, 100}, {200, 100}, {}},
                          {MeasureKind::Protractor, {300, 300}, {400, 300}, {300, 200}}};
        auto scenePath = root / "wavelength-and-measurements.lightscene";
        check(saveScene(s, scenePath.u8string()), "save educational scene");
        Scene restored;
        check(loadScene(restored, scenePath.u8string()) && restored.lasers[0].wavelength == 505 &&
                  restored.measurements.size() == 2,
              "wavelength and both measurement types survive round trip");
        auto rays = traceScene(restored);
        bool refracted = false, exactParents = true;
        for (int i = 0; i < static_cast<int>(rays.size()); ++i) {
            check(rays[i].wavelength == 505, "custom wavelength reaches all traced segments");
            if (rays[i].parent >= 0)
                exactParents = exactParents && rays[i].parent < i &&
                               Vector2Distance(rays[rays[i].parent].end, rays[i].start) < .1f;
            if (rays[i].event == RayEvent::Refract) {
                refracted = true;
                auto d = Vector2Normalize(Vector2Subtract(rays[i].end, rays[i].start));
                float sin1 = std::sqrt(std::max(0.f, 1 - std::pow(Vector2DotProduct(d, rays[i].normal), 2.f)));
                float sin2 =
                    std::sqrt(std::max(0.f, 1 - std::pow(Vector2DotProduct(rays[i].outgoing, rays[i].normal), 2.f)));
                check(std::abs(rays[i].fromIndex * sin1 - rays[i].toIndex * sin2) < .002f,
                      "interaction metadata satisfies Snell's law");
                check(interactionExplanation(rays[i]).find("asin") != std::string::npos,
                      "refraction explanation contains the calculation");
            }
        }
        check(refracted && exactParents, "ray step parent links connect actual interactions");
        auto splitScene = makeScene(Preset::SplitterLab);
        splitScene.lasers[0].wavelength = 550;
        auto splitRays = traceScene(splitScene);
        auto children = rayChildren(splitRays, 0);
        check(splitRays[0].event == RayEvent::Splitter && children.size() == 2,
              "split interaction exposes both outgoing children");
        check(splitRays[children[0]].parent == 0 && splitRays[children[1]].parent == 0,
              "split branches share the correct parent");
        check(std::abs(splitRays[children[0]].power + splitRays[children[1]].power - splitRays[0].power) < .0001f,
              "branch power conservation is unchanged");
        check(rayAncestors(splitRays, children[1]).size() == 2, "reflected branch steps back to splitter");
        check(rayChildren(splitRays, -1).empty(), "no selected ray has no step children");
        a.scene = splitScene;
        a.ensureSurfaceIds();
        a.rays = traceScene(a.scene);
        a.selectRay(0);
        a.scene.lasers[0].wavelength = 620;
        BeginTextureMode(texture);
        a.render();
        EndTextureMode();
        check(a.selectedRay >= 0 && a.rays[a.selectedRay].wavelength == 620,
              "selected interaction follows live wavelength changes");
        Prism tirPrism;
        tirPrism.angle = 0;
        auto tirRays = traceRay(Vector2Add(tirPrism.center, {0, 10}), {1, 0}, {}, 8, {tirPrism}, 550, true);
        bool explainedTir = false;
        for (const auto& r : tirRays)
            if (r.event == RayEvent::TotalInternalReflection)
                explainedTir = interactionExplanation(r).find("Critical angle") != std::string::npos;
        check(explainedTir, "total internal reflection exposes a critical-angle explanation");

        Prism lens;
        lens.lens = LensShape::PlanoConvex;
        lens.center = {450, 352};
        lens.angle = 0;
        lens.radius = 65;
        lens.glass = Glass::Crown;
        for (bool flipped : {false, true}) {
            lens.flipped = flipped;
            auto focus = lensFocalPoints(lens, 589);
            auto path = traceRay({100, 352.05f}, {1, 0}, {}, 8, {lens}, 589, false);
            bool found = false;
            for (const auto& r : path)
                if (r.event == RayEvent::Refract && r.toIndex == 1) {
                    float along = (352 - r.end.y) / r.outgoing.y;
                    float x = r.end.x + along * r.outgoing.x;
                    check(std::abs(x - focus.back.x) < 1.f,
                          "thick-lens back focal marker agrees with a paraxial traced ray");
                    found = true;
                }
            check(focus.valid && found, "focus exists for both lens orientations");
        }
        lens.lens = LensShape::Biconcave;
        auto virtualFocus = lensFocalPoints(lens, 589);
        check(virtualFocus.valid && virtualFocus.effectiveCm < 0, "diverging lens has virtual focal markers");
        lens.lens = LensShape::Prism;
        check(!lensFocalPoints(lens, 589).valid, "triangular prism has no fictitious lens focus");
        check(std::abs(measuredAngle({0, 0}, {100, 0}, {0, 100}) - 90) < .001f, "protractor measures a right angle");
        check(!std::isfinite(measuredAngle({0, 0}, {0, 0}, {0, 100})), "degenerate protractor has no fabricated angle");
        a.scene = restored;
        a.selected = -1;
        a.selectedMeasurement = 0;
        a.duplicateSelection();
        check(a.scene.measurements.size() == 3, "measurements can be duplicated");
        a.eraseSelection();
        a.undo();
        a.redo();
        check(a.scene.measurements.size() == 2, "measurement removal supports redo");

        a.scene = makeScene(Preset::Dispersion);
        a.scene.measurements = restored.measurements;
        a.notebook.title = "Refraction <experiment>";
        a.notebook.hypothesis = "Shorter wavelengths bend more.";
        a.notebook.notes = "Measure first, then compare.\nQuotes: \"test\"";
        a.notebook.conclusion = "The readings support the hypothesis.";
        a.ensureSurfaceIds();
        a.rays = traceScene(a.scene);
        a.readings = readDetectors(a.scene, a.rays);
        a.selectRay(0);
        a.captureObservation(texture);
        check(a.notebook.entries.size() == 1 && a.notebook.entries[0].screenshot.size() > 100,
              "notebook captures a real bench screenshot");
        const auto entry = a.notebook.entries[0];
        a.scene.lasers[0].angle = 37;
        check(a.notebook.entries[0].sceneFile == entry.sceneFile && entry.sceneFile != sceneData(a.scene),
              "captured settings remain immutable when scene changes");
        check(entry.measurements.find("90.00") != std::string::npos &&
                  entry.measurements.find("Selected interaction") != std::string::npos,
              "capture records measurements and the selected ray explanation");
        a.library = std::make_unique<SceneLibrary>(root / "autosave-scenes");
        a.notebook.notes = "Separate capture draft";
        // Capture selected the new observation: typing must update it without an Edit/Save step.
        a.focusNotebookAt({400, 400});
        a.notebookKeyInput(KEY_A, true, false);
        a.notebookInsertText("Updated observation notes");
        check(a.notebook.entries[0].notes == "Updated observation notes" &&
                  a.notebook.entries[0].screenshot == entry.screenshot &&
                  a.notebook.entries[0].sceneFile == entry.sceneFile &&
                  a.notebook.entries[0].spectrumCsv == entry.spectrumCsv &&
                  a.notebook.entries[0].time == entry.time && a.notebook.notes == "Separate capture draft",
              "typing immediately updates captured notes and preserves evidence and draft");
        ExperimentNotebook autosaved;
        auto autosavePath = a.library->scenesDirectory().parent_path() / "experiments.labbook";
        check(autosaved.load(autosavePath) && autosaved.entries[0].notes == "Updated observation notes",
              "observation text autosaves to disk without closing the notebook");
        a.notebookKeyInput(KEY_BACKSPACE, false, false);
        check(a.notebook.entries[0].notes == "Updated observation note" && autosaved.load(autosavePath) &&
                  autosaved.entries[0].notes == "Updated observation note",
              "backspace immediately updates and persists notes");
        const auto sceneBeforeDelete = sceneData(a.scene);
        a.deleteObservation(0);
        check(a.notebook.entries.size() == 1 && a.notebook.entries[0].notes.empty() &&
                  autosaved.load(autosavePath) && autosaved.entries.size() == 1 && autosaved.entries[0].notes.empty(),
              "deleting the last observation clears its text in memory and on disk");
        a.undoNotebook();
        check(a.notebook.entries.size() == 1 && a.notebook.entries[0].notes == "Updated observation note" &&
                  a.notebook.entries[0].screenshot == entry.screenshot &&
                  sceneData(a.scene) == sceneBeforeDelete && autosaved.load(autosavePath) && autosaved.entries.size() == 1,
              "notebook undo restores deleted text and evidence without changing the simulation");
        a.clearObservation(0);
        check(a.notebook.entries[0].title.empty() && a.notebook.entries[0].hypothesis.empty() &&
                  a.notebook.entries[0].notes.empty() && a.notebook.entries[0].conclusion.empty() &&
                  a.notebook.entries[0].screenshot == entry.screenshot &&
                  a.notebook.entries[0].sceneFile == entry.sceneFile,
              "clear empties all text but keeps the observation and captured evidence");
        a.clearObservation(0); // Repeated clears must not consume undo history.
        a.undoNotebook();
        check(a.notebook.entries[0].notes == "Updated observation note",
              "undo restores cleared text, including after a repeated empty clear");
        a.notebook.entries.push_back(entry);
        a.editObservation(1);
        a.focusNotebookAt({400, 400});
        a.notebookKeyInput(KEY_A, true, false);
        a.notebookInsertText("Second observation");
        check(a.notebook.entries[0].notes == "Updated observation note" &&
                  a.notebook.entries[1].notes == "Second observation",
              "switching observations routes typing to the selected observation");
        a.deleteObservation(1);
        a.deleteObservation(0);
        a.undoNotebook();
        a.undoNotebook();
        check(a.notebook.entries.size() == 2 && a.notebook.entries[1].notes == "Second observation",
              "successive notebook undos restore deleted observations in order");
        a.deleteObservation(1);
        a.editObservation(0);
        a.focusNotebookAt({400, 400});
        a.notebookKeyInput(KEY_A, true, false);
        a.notebookInsertText(entry.notes);
        auto bookPath = root / "notebook.labbook";
        check(a.notebook.save(bookPath), "notebook saves atomically");
        ExperimentNotebook book;
        check(book.load(bookPath) && book.entries.size() == 1 && book.notes == a.notebook.notes &&
                  book.entries[0].screenshot == entry.screenshot,
              "notebook reload preserves text, observations and screenshot");
        auto reportPath = root / "class-report.html";
        check(book.exportHtml(reportPath), "export class report");
        std::ifstream file(reportPath);
        std::string reportHtml((std::istreambuf_iterator<char>(file)), {});
        {
            std::ofstream preview("education-report-preview.html");
            preview << reportHtml;
        }
        check(reportHtml.find("Refraction &lt;experiment&gt;") != std::string::npos,
              "report escapes user-supplied HTML");
        check(reportHtml.find("data:image/png;base64,") != std::string::npos &&
                  reportHtml.find("Download detector CSV") != std::string::npos &&
                  reportHtml.find(".lightscene") != std::string::npos,
              "report embeds screenshot, CSV and captured scene without external assets");
        auto readReport = [](const std::filesystem::path& path) {
            std::ifstream input(path);
            return std::string((std::istreambuf_iterator<char>(input)), {});
        };
        auto attachment = [](const std::string& data) {
            return encodeBase64(reinterpret_cast<const unsigned char*>(data.data()), data.size());
        };
        const auto originalScene = a.scene;
        const auto originalNotebook = a.notebook;
        a.notebook.entries[0].notes = "Note with attached screen";
        a.scene = makeScene(Preset::Relay);
        a.captureObservation(texture);
        const auto attached = a.notebook.entries[0];
        check(a.notebook.entries.size() == 1 && attached.sceneFile == sceneData(a.scene) &&
                  attached.screenshot != entry.screenshot && attached.notes == "Note with attached screen",
              "Capture screen replaces selected note attachment and preserves its text");
        a.scene = makeScene(Preset::Blank);
        auto livePath = root / "attached-report.html";
        check(a.exportNotebook(livePath.u8string()), "export notes with explicitly captured screens");
        auto attachedReport = readReport(livePath);
        check(attachedReport.find(attached.screenshot) != std::string::npos &&
                  attachedReport.find(attachment(attached.sceneFile)) != std::string::npos &&
                  attachedReport.find(attachment(sceneData(a.scene))) == std::string::npos &&
                  attachedReport.find("Current lab scene at export") == std::string::npos,
              "changing bench after capture does not change note screenshot or scene in export");
        check(a.notebook.entries[0].screenshot == attached.screenshot && a.notebook.entries.size() == 1,
              "export leaves note attachments unchanged");
        a.notebook.entries.assign(40, attached);
        a.editObservation(0);
        a.captureObservation(texture);
        check(a.notebook.entries.size() == 40 && a.notebook.entries[0].sceneFile == sceneData(a.scene) &&
                  a.notebook.entries[1].sceneFile == attached.sceneFile,
              "recapture works at notebook limit and updates only the selected note");
        // A fresh App starts with a separate draft, so capture creates its first note.
        App draft(true);
        draft.ui.load();
        draft.notebook.notes = "New note";
        draft.captureObservation(texture);
        check(draft.notebook.entries.size() == 1 && draft.notebook.entries[0].notes == "New note",
              "capturing a new draft creates a note with an attached screen");
        const auto firstNote = draft.notebook.entries[0];
        draft.newObservation();
        check(draft.notebook.entries.size() == 2 && draft.notebook.entries[1].title.empty() &&
                  draft.notebook.entries[1].notes.empty() && draft.notebook.entries[1].screenshot.empty(),
              "new observation immediately creates a blank tab without copying text or screen");
        draft.notebookInsertText("Second note title");
        draft.captureObservation(texture);
        check(draft.notebook.entries.size() == 2 && draft.notebook.entries[1].title == "Second note title" &&
                  !draft.notebook.entries[1].screenshot.empty() &&
                  draft.notebook.entries[0].screenshot == firstNote.screenshot,
              "typing and capturing affect only the new tab");
        draft.notebook.entries.resize(40);
        draft.newObservation();
        check(draft.notebook.entries.size() == 40, "new observation respects notebook limit");
        draft.ui.unload();
        check(!draft.exportNotebook((root / "missing-folder" / "report.html").u8string()),
              "failed report write returns failure");
        a.scene = originalScene;
        a.rays = traceScene(a.scene);
        a.readings = readDetectors(a.scene, a.rays);
        a.notebook = originalNotebook;
        a.editObservation(0);
        a.persistNotebook();
        check(encodeBase64(reinterpret_cast<const unsigned char*>("abc"), 3) == "YWJj",
              "report attachments use correct base64 encoding");
        {
            std::ofstream bad(bookPath);
            bad << "LIGHT_LAB_NOTEBOOK 1\ninvalid";
        }
        check(!book.load(bookPath) && book.entries.size() == 1,
              "invalid notebook does not overwrite current observations");

        App named(true);
        named.library = std::make_unique<SceneLibrary>(root / "named-scenes");
        auto namedA = root / "A.lightscene", namedB = root / "B.lightscene";
        check(named.saveNamed(namedA.u8string()), "save named scene before redo context test");
        named.choosePreset(Preset::Blank);
        check(named.saveNamed(namedB.u8string()), "save second named scene");
        named.undo();
        check(named.library->currentPath() == namedA, "undo restores scene save destination");
        named.redo();
        check(named.library->currentPath() == namedB, "redo restores scene save destination");
#ifdef _WIN32
        EducationWindows windows(GetWindowHandle(), true);
        a.studyOpen = a.notebookOpen = true;
        a.studyDetached = a.notebookDetached = true;
        windows.update(a);
        auto study = static_cast<HWND>(windows.studyHandle());
        auto notebook = static_cast<HWND>(windows.notebookHandle());
        check(IsWindow(study) && IsWindow(notebook) && study != notebook,
              "study and notebook have separate desktop windows");
        for (auto window : {study, notebook})
            check(!(GetWindowLongPtrW(window, GWL_STYLE) & WS_CHILD) && !GetWindow(window, GW_OWNER) &&
                      (GetWindowLongPtrW(window, GWL_STYLE) & WS_THICKFRAME),
                  "education panel can move and resize independently of the main window");
        RECT main{}, moved{};
        GetWindowRect(static_cast<HWND>(GetWindowHandle()), &main);
        SetWindowPos(study, nullptr, main.right + 150, main.top, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        GetWindowRect(study, &moved);
        check(moved.left == main.right + 150, "study moves completely outside the bench");
        SetWindowPos(notebook, nullptr, -800, -100, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        GetWindowRect(notebook, &moved);
        check(moved.left == -800 && moved.top == -100, "notebook supports other-monitor negative coordinates");
        auto click = [&](HWND window, Rectangle crop, float x, float y) {
            RECT client{};
            GetClientRect(window, &client);
            float scale = std::min(client.right / crop.width, client.bottom / crop.height);
            int px = static_cast<int>((client.right - crop.width * scale) / 2 + (x - crop.x) * scale);
            int py = static_cast<int>((client.bottom - crop.height * scale) / 2 + (y - crop.y) * scale);
            LPARAM point = MAKELPARAM(px, py);
            SendMessageW(window, WM_LBUTTONDOWN, MK_LBUTTON, point);
            SendMessageW(window, WM_LBUTTONUP, 0, point);
            windows.update(a);
        };
        constexpr Rectangle studyCrop{832, 148, 432, 552}, notebookCrop{305, 90, 951, 669};
        SetWindowPos(study, nullptr, 0, 0, 600, 800, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        click(study, studyCrop, 1180, 212);
        check(a.studyTab == 2, "resized floating study tabs receive mapped mouse input");
        a.selected = -2;
        a.selectedLaser = 0;
        a.scene.lasers[0].wavelength = 0;
        click(study, studyCrop, 1050, 378);
        check(a.scene.lasers[0].wavelength > 400 && a.scene.lasers[0].wavelength < 700,
              "floating wavelength controls edit the live scene");
        click(notebook, notebookCrop, 400, 190);
        auto title = a.notebook.entries[0].title;
        SendMessageW(notebook, WM_CHAR, '!', 0);
        check(a.notebook.entries[0].title == title + "!", "notebook accepts native keyboard text input");
        SendMessageW(notebook, WM_KEYDOWN, VK_BACK, 0);
        check(a.notebook.entries[0].title == title, "native notebook backspace edits the selected field");
        SendMessageW(notebook, WM_KEYDOWN, VK_TAB, 0);
        auto hypothesis = a.notebook.entries[0].hypothesis;
        SendMessageW(notebook, WM_CHAR, '?', 0);
        check(a.notebook.entries[0].hypothesis == hypothesis + "?", "native Tab changes notebook fields");
        auto capturePanel = [&](HWND window, const char* path) {
            RECT client{};
            GetClientRect(window, &client);
            BITMAPINFO info{};
            info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            info.bmiHeader.biWidth = client.right;
            info.bmiHeader.biHeight = -client.bottom;
            info.bmiHeader.biPlanes = 1;
            info.bmiHeader.biBitCount = 32;
            void* bits = nullptr;
            HBITMAP bitmap = CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
            HDC dc = CreateCompatibleDC(nullptr);
            auto previous = SelectObject(dc, bitmap);
            HBRUSH marker = CreateSolidBrush(RGB(255, 0, 255));
            FillRect(dc, &client, marker);
            DeleteObject(marker);
            SendMessageW(window, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(dc), PRF_CLIENT);
            GdiFlush();
            auto* pixels = static_cast<unsigned char*>(bits);
            std::uint64_t hash = 14695981039346656037ull;
            std::set<unsigned> colors;
            Image image = GenImageColor(client.right, client.bottom, BLACK);
            auto* rgba = static_cast<unsigned char*>(image.data);
            for (int i = 0; i < client.right * client.bottom; ++i) {
                unsigned rgb = (pixels[i * 4 + 2] << 16) | (pixels[i * 4 + 1] << 8) | pixels[i * 4];
                colors.insert(rgb);
                hash = (hash ^ rgb) * 1099511628211ull;
                rgba[i * 4] = pixels[i * 4 + 2];
                rgba[i * 4 + 1] = pixels[i * 4 + 1];
                rgba[i * 4 + 2] = pixels[i * 4];
                rgba[i * 4 + 3] = 255;
            }
            if (path)
                ExportImage(image, path);
            UnloadImage(image);
            SelectObject(dc, previous);
            DeleteObject(bitmap);
            DeleteDC(dc);
            return std::make_pair(hash, colors.size());
        };
        auto studyFrame = capturePanel(study, "education-study-native.png");
        auto notebookFrame = capturePanel(notebook, "education-notebook-native.png");
        check(studyFrame.second > 100 && notebookFrame.second > 100,
              "both native panels present complete rendered frames");
        for (int i = 0; i < 5; ++i) {
            SendMessageW(study, WM_ERASEBKGND, 0, 0);
            SendMessageW(notebook, WM_ERASEBKGND, 0, 0);
            check(capturePanel(study, nullptr) == studyFrame && capturePanel(notebook, nullptr) == notebookFrame,
                  "repeated native repaints preserve the complete frame without clearing it");
        }
        a.focusNotebookAt({400, 400});
        a.notebookKeyInput(KEY_A, true, false);
        a.notebookInsertText("UTF-8: \xc3\xa9");
        a.notebookKeyInput(KEY_BACKSPACE, false, false);
        check(a.notebook.entries[0].notes == "UTF-8: ", "notebook deletes whole UTF-8 characters");
        click(notebook, notebookCrop, 1050, 300);
        check(a.captureNotebookRequested, "floating notebook can request a canvas observation");
        a.captureNotebookRequested = false;
        click(notebook, notebookCrop, 1050, 348);
        check(a.notebookExportRequested && windows.dialogOwner(GetWindowHandle()) == notebook,
              "report export belongs to the floating notebook window");
        a.notebookExportRequested = false;
        auto savedTitle = a.notebook.entries[0].title;
        SendMessageW(notebook, WM_CLOSE, 0, 0);
        windows.update(a);
        check(!windows.notebookHandle() && windows.studyHandle() == study && a.notebook.entries[0].title == savedTitle,
              "closing notebook preserves its contents and the study window");
        a.notebookOpen = true;
        windows.update(a);
        notebook = static_cast<HWND>(windows.notebookHandle());
        RECT reopened{};
        GetWindowRect(notebook, &reopened);
        check(reopened.left == moved.left && reopened.top == moved.top,
              "notebook reopens at its remembered desktop position");
        click(study, studyCrop, 1180, 170);
        windows.update(a);
        check(!a.studyDetached && a.studyOpen && !windows.studyHandle(),
              "Dock returns study to the main app without closing it");
        a.studyDetached = true;
        windows.update(a);
        check(windows.studyHandle() && a.studyTab == 2, "popping study out preserves the selected tab");
        click(notebook, notebookCrop, 1090, 120);
        windows.update(a);
        check(!a.notebookDetached && a.notebookOpen && !windows.notebookHandle(),
              "Dock returns notebook to the main app and preserves its draft");
        windows.closeAll();
#endif
        report << "PASS " << count << " education checks\n";
        return 0;
    } catch (const std::exception& error) {
        report << "FAIL education checks: " << error.what() << '\n';
        return 2;
    }
}
} // namespace lightlab
