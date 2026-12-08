#include "app.hpp"
#include "raymath.h"
#include <algorithm>
#include <cmath>
#include <ctime>
#include <sstream>

namespace lightlab {
namespace {
constexpr Rectangle studyBounds{832, 148, 432, 552};

struct PanelUi {
    Ui& base;
    Vector2 offset;
    const Pointer& pointer;

    Rectangle translate(Rectangle r) const {
        r.x += offset.x;
        r.y += offset.y;
        return r;
    }

    void text(const std::string& s, float x, float y, float size, Color c = ink, bool bold = false) {
        base.text(s, x + offset.x, y + offset.y, size, c, bold);
    }

    void center(const std::string& s, float x, float y, float size, Color c = ink, bool bold = false) {
        base.center(s, x + offset.x, y + offset.y, size, c, bold);
    }

    float wrapped(const std::string& s, float x, float y, float width, float size, Color c = ink) {
        return base.wrapped(s, x + offset.x, y + offset.y, width, size, c);
    }

    bool button(Rectangle r, const std::string& s, bool selected = false, bool enabled = true) {
        return base.button(translate(r), s, selected, enabled);
    }

    bool toggle(Rectangle r, const std::string& s, bool checked) { return base.toggle(translate(r), s, checked); }

    bool slider(const std::string& id, Rectangle r, float& value, float lo, float hi) {
        return base.slider(id, translate(r), value, lo, hi);
    }

    bool hovered(Rectangle r) const { return base.hovered(translate(r)); }

    void hint(Rectangle r, const std::string& s) { base.hint(translate(r), s); }

    void card(Rectangle rect) {
        DrawRectangleRounded(translate(rect), .08f, 8, panelCard);
        DrawRectangleRoundedLinesEx(translate(rect), .08f, 8, 1, border);
    }
};

Vector2 onBench(Vector2 point) {
    return Vector2Add(point, {canvas.x, canvas.y});
}

float referenceWavelength(const App& app) {
    if (app.selectedLaser >= 0 && app.selectedLaser < static_cast<int>(app.scene.lasers.size())) {
        auto bands = sourceSpectrum(app.scene.lasers[app.selectedLaser]);
        if (bands.size() == 1)
            return bands.front().wavelength;
    }
    return 589;
}

void cross(Vector2 p, Color color) {
    DrawCircleV(p, 7, paper);
    DrawLineEx({p.x - 5, p.y}, {p.x + 5, p.y}, 2, color);
    DrawLineEx({p.x, p.y - 5}, {p.x, p.y + 5}, 2, color);
}
}

Rectangle App::studyPanelBounds() const {
    return {studyBounds.x + studyOffset.x, studyBounds.y + studyOffset.y, studyBounds.width, studyBounds.height};
}

void App::redo() {
    if (future.empty())
        return;
    if (library && library->context().path != future.back().context.path && !library->preserve(scene)) {
        status = library->error();
        statusTime = 4;
        return;
    }
    if (history.size() >= 40)
        history.erase(history.begin());
    history.push_back({scene, library ? library->context() : SceneContext{}});
    scene = future.back().scene;
    if (library)
        library->restoreContext(future.back().context);
    future.pop_back();
    selected = -1;
    selectedPrism = selectedLaser = selectedMeasurement = -1;
    drag = Drag::None;
    ensureSurfaceIds();
}

void App::duplicateSelection() {
    if (selectedMeasurement >= 0 && selectedMeasurement < static_cast<int>(scene.measurements.size())) {
        if (scene.measurements.size() >= 32) {
            status = "Measurement limit: 32";
            statusTime = 3;
            return;
        }
        auto copy = scene.measurements[selectedMeasurement];
        checkpoint();
        Vector2 lo = Vector2Min(copy.a, copy.b), hi = Vector2Max(copy.a, copy.b);
        if (copy.kind == MeasureKind::Protractor) {
            lo = Vector2Min(lo, copy.c);
            hi = Vector2Max(hi, copy.c);
        }
        Vector2 offset{std::clamp(24.f, -lo.x, worldWidth - hi.x), std::clamp(24.f, -lo.y, worldHeight - hi.y)};
        copy.a = Vector2Add(copy.a, offset);
        copy.b = Vector2Add(copy.b, offset);
        if (copy.kind == MeasureKind::Protractor)
            copy.c = Vector2Add(copy.c, offset);
        scene.measurements.push_back(copy);
        selectedMeasurement = static_cast<int>(scene.measurements.size()) - 1;
    } else if (selected == -2 && selectedLaser >= 0 && selectedLaser < static_cast<int>(scene.lasers.size())) {
        if (scene.lasers.size() >= maxLasers) {
            status = "Scene limit: 16 lasers";
            statusTime = 3;
            return;
        }
        auto copy = scene.lasers[selectedLaser];
        checkpoint();
        copy.id = 0;
        copy.position = keepInside(Vector2Add(copy.position, {24, 24}));
        scene.lasers.push_back(fitEmitter(copy));
        selectedLaser = static_cast<int>(scene.lasers.size()) - 1;
    } else if (selected == -3 && selectedPrism >= 0 && selectedPrism < static_cast<int>(scene.prisms.size())) {
        if (scene.prisms.size() >= 16) {
            status = "Scene limit: 16 glass objects";
            statusTime = 3;
            return;
        }
        auto copy = scene.prisms[selectedPrism];
        checkpoint();
        copy.id = 0;
        copy.center = Vector2Add(copy.center, {24, 24});
        scene.prisms.push_back(fitPrism(copy));
        selectedPrism = static_cast<int>(scene.prisms.size()) - 1;
    } else if (selected >= 0 && selected < static_cast<int>(scene.surfaces.size())) {
        if (scene.surfaces.size() >= 64) {
            status = "Scene limit: 64 surfaces";
            statusTime = 3;
            return;
        }
        auto copy = scene.surfaces[selected];
        checkpoint();
        copy.id = 0;
        auto lo = Vector2Min(copy.start, copy.end), hi = Vector2Max(copy.start, copy.end);
        Vector2 offset{std::clamp(24.f, 12 - lo.x, worldWidth - 12 - hi.x),
                       std::clamp(24.f, 12 - lo.y, worldHeight - 12 - hi.y)};
        copy.start = Vector2Add(copy.start, offset);
        copy.end = Vector2Add(copy.end, offset);
        scene.surfaces.push_back(copy);
        selected = static_cast<int>(scene.surfaces.size()) - 1;
    } else
        return;
    ensureSurfaceIds();
    tool = Tool::Select;
    drag = Drag::None;
    status = "Duplicated. Drag the copy to position it. Ctrl+Z undoes; Ctrl+Y redoes.";
    statusTime = 4;
}

void App::selectRay(int index) {
    if (index != selectedRay)
        physicsScroll = 0;
    if (index < 0 || index >= static_cast<int>(rays.size())) {
        selectedRay = -1;
        raySourceId = 0;
        return;
    }
    const auto& ray = rays[index];
    if (ray.source >= scene.lasers.size())
        return;
    selectedRay = index;
    raySourceId = scene.lasers[ray.source].id;
    rayEmission = ray.rayIndex;
    rayPath = ray.pathIndex;
    rayWavelength = ray.wavelength;
}

bool App::handleStudyInput() {
    if (studyOpen && !studyDetached) {
        auto bounds = studyPanelBounds();
        if (ui.pointer.pressed &&
            CheckCollisionPointRec(ui.pointer.position, {bounds.x, bounds.y, bounds.width - 128, 42})) {
            studyDragging = true;
            studyDragAnchor = Vector2Subtract(ui.pointer.position, studyOffset);
        }
        if (studyDragging) {
            if (ui.pointer.down) {
                studyOffset = Vector2Subtract(ui.pointer.position, studyDragAnchor);
                studyOffset.x = std::clamp(studyOffset.x, -studyBounds.x, 1280 - studyBounds.width - studyBounds.x);
                studyOffset.y = std::clamp(studyOffset.y, 72 - studyBounds.y, 776 - studyBounds.height - studyBounds.y);
            }
            if (ui.pointer.released)
                studyDragging = false;
            return true;
        }
        if (CheckCollisionPointRec(ui.pointer.position, bounds))
            return true;
    }
    bool inside = ui.hovered(canvas);
    Vector2 point = keepInside(Vector2Subtract(ui.pointer.position, {canvas.x, canvas.y}));
    if (tool == Tool::InspectRay) {
        if (inside && ui.pointer.pressed) {
            float nearest = 11;
            int found = -1;
            for (int i = 0; i < static_cast<int>(rays.size()); ++i) {
                const auto& ray = rays[i];
                if (!ray.visible)
                    continue;
                auto direction = Vector2Subtract(ray.end, ray.start);
                float length2 = Vector2LengthSqr(direction);
                float along =
                    length2 > 0 ? std::clamp(Vector2DotProduct(Vector2Subtract(point, ray.start), direction) / length2,
                                             0.f, 1.f)
                                : 0;
                float distance = Vector2Distance(point, Vector2Add(ray.start, Vector2Scale(direction, along)));
                if (distance < nearest) {
                    nearest = distance;
                    found = i;
                }
            }
            selectRay(found);
        }
        return true;
    }
    if (tool == Tool::Ruler) {
        if (inside && ui.pointer.pressed) {
            measurementDraft = {};
            measurementDraft.a = measurementDraft.b = point;
            measurementStep = 1;
        }
        if (measurementStep && ui.pointer.down)
            measurementDraft.b = point;
        if (measurementStep && ui.pointer.released) {
            measurementDraft.b = point;
            if (Vector2Distance(measurementDraft.a, point) >= 3 && scene.measurements.size() < 32) {
                checkpoint();
                scene.measurements.push_back(measurementDraft);
                selectedMeasurement = static_cast<int>(scene.measurements.size()) - 1;
                selected = -1;
            }
            measurementStep = 0;
            tool = Tool::Select;
        }
        return true;
    }
    if (tool == Tool::Protractor) {
        if (inside && ui.pointer.pressed) {
            if (!measurementStep) {
                measurementDraft = {};
                measurementDraft.kind = MeasureKind::Protractor;
                measurementDraft.a = point;
                measurementStep = 1;
            } else if (Vector2Distance(point, measurementDraft.a) >= 3) {
                if (measurementStep == 1) {
                    measurementDraft.b = point;
                    measurementStep = 2;
                } else {
                    measurementDraft.c = point;
                    if (scene.measurements.size() < 32) {
                        checkpoint();
                        scene.measurements.push_back(measurementDraft);
                        selectedMeasurement = static_cast<int>(scene.measurements.size()) - 1;
                        selected = -1;
                    }
                    measurementStep = 0;
                    tool = Tool::Select;
                }
            }
        }
        return true;
    }
    if (tool != Tool::Select)
        return false;
    if (inside && ui.pointer.pressed) {
        selectedMeasurement = -1;
        measurementHandle = -1;
        for (int i = static_cast<int>(scene.measurements.size()) - 1; i >= 0; --i) {
            const auto& m = scene.measurements[i];
            if (Vector2Distance(point, m.a) < 9)
                measurementHandle = 0;
            else if (Vector2Distance(point, m.b) < 9)
                measurementHandle = 1;
            else if (m.kind == MeasureKind::Protractor && Vector2Distance(point, m.c) < 9)
                measurementHandle = 2;
            else if (CheckCollisionPointLine(point, m.a, m.b, 5) ||
                     (m.kind == MeasureKind::Protractor && CheckCollisionPointLine(point, m.a, m.c, 5)))
                measurementHandle = 3;
            if (measurementHandle >= 0) {
                selectedMeasurement = i;
                selected = -1;
                drag = Drag::None;
                measurementOriginal = m;
                measurementAnchor = point;
                measurementCheckpoint = false;
                break;
            }
        }
    }
    if (measurementHandle < 0 || selectedMeasurement < 0 ||
        selectedMeasurement >= static_cast<int>(scene.measurements.size()))
        return false;
    auto& m = scene.measurements[selectedMeasurement];
    if (ui.pointer.down) {
        if (!measurementCheckpoint && Vector2Distance(point, measurementAnchor) > .01f) {
            checkpoint();
            measurementCheckpoint = true;
        }
        if (measurementHandle == 0)
            m.a = point;
        else if (measurementHandle == 1)
            m.b = point;
        else if (measurementHandle == 2)
            m.c = point;
        else {
            auto lo = Vector2Min(measurementOriginal.a, measurementOriginal.b),
                 hi = Vector2Max(measurementOriginal.a, measurementOriginal.b);
            if (m.kind == MeasureKind::Protractor) {
                lo = Vector2Min(lo, measurementOriginal.c);
                hi = Vector2Max(hi, measurementOriginal.c);
            }
            auto delta = Vector2Subtract(point, measurementAnchor);
            delta = {std::clamp(delta.x, -lo.x, worldWidth - hi.x), std::clamp(delta.y, -lo.y, worldHeight - hi.y)};
            m.a = Vector2Add(measurementOriginal.a, delta);
            m.b = Vector2Add(measurementOriginal.b, delta);
            if (m.kind == MeasureKind::Protractor)
                m.c = Vector2Add(measurementOriginal.c, delta);
        }
    }
    if (ui.pointer.released)
        measurementHandle = -1;
    return true;
}

void App::drawStudyOverlay() {
    // Resolve the selected interaction from its source and emitted wavelength after every retrace.
    selectedRay = -1;
    float nearestBand = 10000;
    if (raySourceId)
        for (int i = 0; i < static_cast<int>(rays.size()); ++i) {
            const auto& r = rays[i];
            if (r.source < scene.lasers.size() && scene.lasers[r.source].id == raySourceId &&
                r.rayIndex == rayEmission && r.pathIndex == rayPath &&
                std::abs(r.wavelength - rayWavelength) < nearestBand) {
                selectedRay = i;
                nearestBand = std::abs(r.wavelength - rayWavelength);
            }
        }
    if (selectedRay >= 0)
        rayWavelength = rays[selectedRay].wavelength;
    if (selectedRay >= 0) {
        auto ancestors = rayAncestors(rays, selectedRay);
        for (size_t i = 0; i < ancestors.size(); ++i) {
            const auto& r = rays[ancestors[i]];
            DrawLineEx(onBench(r.start), onBench(r.end), 5, Fade(WHITE, .65f));
            auto point = onBench(r.end);
            DrawCircleV(point, 12, paper);
            DrawCircleLinesV(point, 12, detectorColor);
            ui.center(std::to_string(i + 1), point.x, point.y - 9, 18, WHITE, true);
        }
        const auto& r = rays[selectedRay];
        auto p = onBench(r.end);
        DrawLineEx(Vector2Subtract(p, Vector2Scale(r.normal, 45)), Vector2Add(p, Vector2Scale(r.normal, 45)), 1.5f,
                   prismColor);
    }
    if (focalMarkers) {
        float wavelength = referenceWavelength(*this);
        for (size_t i = 0; i < scene.prisms.size(); ++i) {
            auto focus = lensFocalPoints(scene.prisms[i], wavelength);
            if (!focus.valid)
                continue;
            DrawLineEx(onBench(focus.front), onBench(focus.back), 1, Fade(prismColor, .2f));
            cross(onBench(focus.front), detectorColor);
            cross(onBench(focus.back), GOLD);
            ui.tag(std::string("F") + std::to_string(i + 1) + (focus.effectiveCm < 0 ? " virtual" : ""),
                   canvas.x + focus.front.x + 35, canvas.y + focus.front.y - 33, 18, detectorColor);
            ui.tag(std::string("F'") + std::to_string(i + 1) + (focus.effectiveCm < 0 ? " virtual" : ""),
                   canvas.x + focus.back.x + 35, canvas.y + focus.back.y + 8, 18, GOLD);
        }
    }
    auto drawMeasure = [&](const Measurement& m, int index, bool active) {
        auto a = onBench(m.a), b = onBench(m.b), c = onBench(m.c);
        Color color = active ? WHITE : detectorColor;
        DrawLineEx(a, b, 2, color);
        if (m.kind == MeasureKind::Ruler) {
            float length = Vector2Distance(a, b);
            auto tangent = Vector2Normalize(Vector2Subtract(b, a));
            Vector2 normal{-tangent.y, tangent.x};
            for (float distance = 0; distance <= length; distance += 10) {
                auto p = Vector2Add(a, Vector2Scale(tangent, distance));
                DrawLineEx(p, Vector2Add(p, Vector2Scale(normal, std::fmod(distance, 50) < 1 ? 9.f : 5.f)), 1, color);
            }
            auto mid = Vector2Scale(Vector2Add(a, b), .5f);
            ui.tag(TextFormat("R%d  %.2f cm", index + 1, toCentimeters(length)), mid.x, mid.y - 33, 20, color);
        } else {
            DrawLineEx(a, c, 2, color);
            float start = std::atan2(b.y - a.y, b.x - a.x), end = std::atan2(c.y - a.y, c.x - a.x);
            float delta = std::remainder(end - start, 2 * PI);
            for (int i = 0; i < 32; ++i) {
                float t1 = start + delta * i / 32, t2 = start + delta * (i + 1) / 32;
                DrawLineEx(Vector2Add(a, {30 * std::cos(t1), 30 * std::sin(t1)}),
                           Vector2Add(a, {30 * std::cos(t2), 30 * std::sin(t2)}), 1, color);
            }
            float angle = measuredAngle(m.a, m.b, m.c);
            ui.tag(std::isfinite(angle) ? TextFormat("P%d  %.2f deg", index + 1, angle)
                                        : "Separate the arms to measure",
                   a.x + 120, a.y + 12, 20, color);
            DrawCircleV(c, 5, paper);
            DrawCircleLinesV(c, 5, color);
        }
        for (auto p : {a, b}) {
            DrawCircleV(p, 5, paper);
            DrawCircleLinesV(p, 5, color);
        }
    };
    for (int i = 0; i < static_cast<int>(scene.measurements.size()); ++i)
        drawMeasure(scene.measurements[i], i, selectedMeasurement == i);
    if (measurementStep && (tool == Tool::Ruler || tool == Tool::Protractor)) {
        auto draft = measurementDraft;
        auto point = keepInside(Vector2Subtract(ui.pointer.position, {canvas.x, canvas.y}));
        if (tool == Tool::Protractor) {
            if (measurementStep == 1)
                draft.b = draft.c = point;
            else
                draft.c = point;
        }
        drawMeasure(draft, static_cast<int>(scene.measurements.size()), true);
    }
}

void App::drawStudy() {
    PanelUi ui{this->ui, studyOffset, this->ui.pointer};
    DrawRectangleRounded(studyPanelBounds(), .035f, 8, Color{17, 28, 44, 250});
    DrawRectangleRoundedLinesEx(studyPanelBounds(), .035f, 8, 1, border);
    ui.text("Light study", 850, 157, 26, ink, true);
    DrawRectangleRec(ui.translate({850, 189, 398, 2}), border);
    ui.hint({850, 153, 285, 36}, studyDetached ? "Move this window using its desktop title bar."
                                               : "Drag this title bar to move the study panel.");
    if (ui.button({1144, 158, 74, 26}, studyDetached ? "Dock" : "Pop out")) {
        studyDetached = !studyDetached;
        studyDragging = false;
    }
    if (ui.button({1224, 158, 26, 26}, "x")) {
        studyOpen = false;
        tool = Tool::Select;
        measurementStep = 0;
    }
    for (int i = 0; i < 3; ++i)
        if (ui.button({850 + i * 132.f, 198, 126, 29}, i == 0 ? "Ray" : i == 1 ? "Measure" : "Source", studyTab == i))
            studyTab = i;
    if (studyTab == 0) {
        if (ui.button({850, 240, 192, 31}, "Pick a ray", tool == Tool::InspectRay)) {
            tool = Tool::InspectRay;
            drag = Drag::None;
        }
        if (ui.button({1050, 240, 198, 31}, "Clear highlight")) {
            selectRay(-1);
            tool = Tool::Select;
        }
        if (selectedRay < 0 || selectedRay >= static_cast<int>(rays.size())) {
            ui.card({850, 286, 398, 128});
            ui.text("Start with a beam", 866, 300, 23, ink, true);
            ui.wrapped("Choose Pick a ray, then click a beam on the canvas to inspect what happens at its endpoint.",
                       866, 339, 365, 20, ink);
            ui.card({850, 430, 398, 170});
            ui.text("Follow the light", 866, 446, 23, ink, true);
            ui.wrapped("Back: previous interaction\nNext: transmitted or main path\nBranch: reflected path at a "
                       "split\nStart: return to the source",
                       866, 486, 365, 20, ink);
            ui.wrapped("Try Prism demo for refraction, or Splitter lab for branching rays.", 866, 624, 365, 20, muted);
            return;
        }
        const auto& ray = rays[selectedRay];
        auto children = rayChildren(rays, selectedRay);
        if (ui.button({850, 284, 91, 29}, "Back", false, ray.parent >= 0))
            selectRay(ray.parent);
        if (ui.button({949, 284, 91, 29}, "Next", false, !children.empty()))
            selectRay(children[0]);
        if (ui.button({1048, 284, 91, 29}, "Branch", false, children.size() > 1))
            selectRay(children[1]);
        if (ui.button({1147, 284, 101, 29}, "Start")) {
            auto path = rayAncestors(rays, selectedRay);
            if (!path.empty())
                selectRay(path.front());
        }
        ui.card({850, 326, 398, 106});
        ui.text(TextFormat("Source %u / ray %d / %.0f nm", static_cast<unsigned>(ray.source + 1), ray.rayIndex + 1,
                           ray.wavelength),
                866, 338, 21, detectorColor, true);
        ui.text(TextFormat("Interaction %u", static_cast<unsigned>(rayAncestors(rays, selectedRay).size())), 866, 371,
                19, muted);
        ui.text(TextFormat("n1  %.4f      n2  %.4f", ray.fromIndex, ray.toIndex), 866, 399, 20, ink, true);
        ui.text("Physics at this point", 856, 448, 21, ink, true);
        this->ui.scrollText(interactionExplanation(ray), ui.translate({856, 483, 386, 130}), 20, physicsScroll);
        ui.wrapped(
            "Scroll above for the full calculation. Angles use the surface normal; very weak paths are not traced.",
            856, 633, 386, 18, muted);
    } else if (studyTab == 1) {
        if (ui.button({850, 240, 192, 32}, "Ruler", tool == Tool::Ruler)) {
            tool = Tool::Ruler;
            measurementStep = 0;
            drag = Drag::None;
        }
        if (ui.button({1050, 240, 198, 32}, "Protractor", tool == Tool::Protractor)) {
            tool = Tool::Protractor;
            measurementStep = 0;
            drag = Drag::None;
        }
        ui.card({850, 286, 398, 84});
        ui.wrapped(tool == Tool::Protractor
                       ? "Click the vertex, first arm, then second arm. Read the smaller angle (0-180 deg)."
                       : "Drag between two points to measure. Use Select to move it or adjust its ends.",
                   866, 299, 366, 20, ink);
        if (ui.toggle({850, 380, 390, 26}, "Focal-point markers", focalMarkers))
            focalMarkers = !focalMarkers;
        ui.card({850, 420, 398, 170});
        ui.text(TextFormat("Reference: %.0f nm", referenceWavelength(*this)), 866, 432, 21, detectorColor, true);
        ui.wrapped("F / F': front and back focal points of an isolated lens in air.\nNegative lenses have virtual "
                   "foci. Wide rays can miss these paraxial predictions.",
                   866, 469, 366, 20, ink);
        if (selected == -3 && selectedPrism >= 0 && selectedPrism < static_cast<int>(scene.prisms.size())) {
            auto f = lensFocalPoints(scene.prisms[selectedPrism], referenceWavelength(*this));
            if (f.valid)
                ui.wrapped(TextFormat("Selected lens: EFL %.2f cm\nVertex distances: front %.2f / back %.2f cm",
                                      f.effectiveCm, f.frontCm, f.backCm),
                           856, 605, 386, 19, detectorColor);
        }
        ui.text(TextFormat("%u / 32 measurements / saved with scene", static_cast<unsigned>(scene.measurements.size())),
                856, 671, 18, muted);
    } else {
        if (scene.lasers.empty()) {
            ui.wrapped("Add a laser to choose its wavelength.", 852, 250, 392, 17, ink);
            return;
        }
        selectedLaser = std::clamp(selectedLaser, 0, static_cast<int>(scene.lasers.size()) - 1);
        if (ui.button({850, 240, 80, 29}, "Prev", false, notebookObservation > 0)) {
            selectedLaser =
                (selectedLaser + static_cast<int>(scene.lasers.size()) - 1) % static_cast<int>(scene.lasers.size());
            selected = -2;
        }
        ui.center(TextFormat("Source %d / %u", selectedLaser + 1, static_cast<unsigned>(scene.lasers.size())), 1048,
                  246, 17, ink, true);
        if (ui.button({1168, 240, 80, 29}, "Next", false, notebookObservation + 1 < static_cast<int>(notebook.entries.size()))) {
            selectedLaser = (selectedLaser + 1) % static_cast<int>(scene.lasers.size());
            selected = -2;
        }
        auto& light = scene.lasers[selectedLaser];
        ui.card({850, 281, 398, 150});
        ui.wrapped(emitterSpectrumLabel(light), 866, 291, 366, 22, ink);
        ui.text("Wavelength / 400-700 nm", 866, 333, 20, ink, true);
        float wavelength = light.wavelength > 0 ? light.wavelength : referenceWavelength(*this);
        Rectangle slider{856, 365, 382, 25};
        if (ui.hovered(slider) && ui.pointer.pressed)
            checkpoint();
        if (ui.slider("study-wavelength", slider, wavelength, 400, 700))
            light.wavelength = std::round(wavelength);
        ui.text(TextFormat("%.0f nm", wavelength), 866, 398, 27, ink, true);
        if (ui.button({1040, 397, 208, 31}, light.wavelength > 0 ? "Single band on" : "Use single band",
                      light.wavelength > 0, light.wavelength == 0)) {
            checkpoint();
            light.wavelength = std::round(wavelength);
        }
        if (ui.button({850, 447, 192, 31}, "- 1 nm")) {
            checkpoint();
            light.wavelength = std::clamp(std::round(wavelength) - 1, 400.f, 700.f);
        }
        if (ui.button({1050, 447, 198, 31}, "+ 1 nm")) {
            checkpoint();
            light.wavelength = std::clamp(std::round(wavelength) + 1, 400.f, 700.f);
        }
        ui.text("Color presets", 856, 496, 21, ink, true);
        for (int i = 0; i < 7; ++i) {
            Rectangle rect{850 + i * 57.f, 528, 51, 32};
            if (ui.button(rect, "", light.wavelength == 0 && light.colorIndex == i)) {
                checkpoint();
                light.colorIndex = i;
                light.wavelength = 0;
            }
            DrawRectangleRounded(ui.translate({rect.x + 6, rect.y + 6, 39, 20}), .15f, 4, lightColors[i]);
            ui.hint(rect, colorNames[i]);
        }
        ui.wrapped("A single wavelength stays one color through a prism. White and mixed presets contain several bands "
                   "that can separate.",
                   856, 588, 386, 20, muted);
    }
}

std::vector<std::string*> App::notebookFields() {
    if (notebookEditing >= 0 && notebookEditing < static_cast<int>(notebook.entries.size())) {
        auto& entry = notebook.entries[notebookEditing];
        return {&entry.title, &entry.hypothesis, &entry.notes, &entry.conclusion};
    }
    return {&notebook.title, &notebook.hypothesis, &notebook.notes, &notebook.conclusion};
}

void App::newObservation() {
    if (notebook.entries.size() >= 40) {
        notebookMessage = "Notebook full. Delete an observation to add another.";
        return;
    }
    notebook.entries.emplace_back();
    editObservation(static_cast<int>(notebook.entries.size()) - 1);
    notebookField = 0;
    notebookCursor = 0;
    notebookMessage = "New observation. Write your notes, then capture a screen.";
    persistNotebook();
}

void App::editObservation(int index) {
    if (index < 0 || index >= static_cast<int>(notebook.entries.size()))
        return;
    notebookEditing = notebookObservation = index;
    notebookField = -1;
    notebookSelectAll = false;
    notebookMessage = "Observation " + std::to_string(index + 1) + ": text changes save automatically.";
}

void App::notebookTextChanged() {
    notebookMessage = notebookEditing >= 0 ? "Observation text saved. Captured data is unchanged."
                                           : "Capture draft saved.";
    persistNotebook();
}

void App::deleteObservation(int index) {
    if (index < 0 || index >= static_cast<int>(notebook.entries.size()))
        return;
    if (notebook.entries.size() == 1) {
        clearObservation(index);
        return;
    }
    // Notebook history is independent of simulation checkpoints.
    if (notebookHistory.size() == 10)
        notebookHistory.erase(notebookHistory.begin());
    notebookHistory.push_back({index, std::move(notebook.entries[index]), true});
    notebook.entries.erase(notebook.entries.begin() + index);
    notebookEditing = notebookObservation = notebookField = -1;
    notebookSelectAll = false;
    if (!notebook.entries.empty())
        editObservation(std::min(index, static_cast<int>(notebook.entries.size()) - 1));
    notebookMessage = "Observation deleted. Undo restores its text and captured data.";
    persistNotebook();
}

void App::clearObservation(int index) {
    if (index < 0 || index >= static_cast<int>(notebook.entries.size()))
        return;
    auto& entry = notebook.entries[index];
    if (entry.title.empty() && entry.hypothesis.empty() && entry.notes.empty() && entry.conclusion.empty())
        return;
    if (notebookHistory.size() == 10)
        notebookHistory.erase(notebookHistory.begin());
    notebookHistory.push_back({index, entry, false});
    entry.title.clear();
    entry.hypothesis.clear();
    entry.notes.clear();
    entry.conclusion.clear();
    editObservation(index);
    notebookMessage = "Observation text cleared. Captured data kept. Undo restores the text.";
    persistNotebook();
}

void App::undoNotebook() {
    if (notebookHistory.empty() || (notebookHistory.back().removed && notebook.entries.size() >= 40))
        return;
    auto action = std::move(notebookHistory.back());
    notebookHistory.pop_back();
    int index = std::min(action.index, static_cast<int>(notebook.entries.size()));
    if (action.removed)
        notebook.entries.insert(notebook.entries.begin() + index, std::move(action.entry));
    else
        notebook.entries[index] = std::move(action.entry);
    editObservation(index);
    notebookMessage = "Notebook action undone. Simulation unchanged.";
    persistNotebook();
}

void App::persistNotebook() {
    if (library && !notebook.save(library->scenesDirectory().parent_path() / "experiments.labbook"))
        notebookMessage = "Could not save the notebook. Export a report to keep a copy.";
}

void App::renderEducationWindow(bool book) {
    auto offset = studyOffset;
    studyOffset = {};
    ui.begin();
    ClearBackground(paper);
    if (book)
        drawNotebook();
    else
        drawStudy();
    ui.finish(false);
    studyOffset = offset;
}

void App::focusNotebookAt(Vector2 position) {
    const Rectangle boxes[] = {{330, 172, 555, 37}, {330, 244, 555, 101}, {330, 382, 555, 139}, {330, 558, 555, 125}};
    auto fields = notebookFields();
    for (int i = 0; i < 4; ++i)
        if (CheckCollisionPointRec(position, boxes[i])) {
            notebookField = i;
            notebookCursor = fields[i]->size();
            notebookSelectAll = false;
            return;
        }
    notebookField = -1;
}

void App::notebookKeyInput(int key, bool control, bool shift) {
    if (key == KEY_ESCAPE) {
        notebookOpen = false;
        notebookField = -1;
        persistNotebook();
        return;
    }
    if (notebookField < 0)
        return;
    auto fields = notebookFields();
    if (key == KEY_TAB) {
        notebookField = (notebookField + (shift ? 3 : 1)) % 4;
        notebookCursor = fields[notebookField]->size();
        notebookSelectAll = false;
    }
    auto& text = *fields[notebookField];
    const auto original = text;
    notebookCursor = std::min(notebookCursor, text.size());
    auto previous = [&] {
        size_t p = notebookCursor ? notebookCursor - 1 : 0;
        while (p && (static_cast<unsigned char>(text[p]) & 0xc0) == 0x80)
            --p;
        return p;
    };
    auto next = [&] {
        size_t p = std::min(text.size(), notebookCursor + 1);
        while (p < text.size() && (static_cast<unsigned char>(text[p]) & 0xc0) == 0x80)
            ++p;
        return p;
    };
    if (control && key == KEY_A)
        notebookSelectAll = true;
    if (control && (key == KEY_C || key == KEY_X) && notebookSelectAll) {
        SetClipboardText(text.c_str());
        if (key == KEY_X) {
            text.clear();
            notebookCursor = 0;
            notebookSelectAll = false;
        }
    }
    if (key == KEY_BACKSPACE) {
        if (notebookSelectAll) {
            text.clear();
            notebookCursor = 0;
            notebookSelectAll = false;
        } else if (notebookCursor) {
            auto start = previous();
            text.erase(start, notebookCursor - start);
            notebookCursor = start;
        }
    }
    if (key == KEY_DELETE) {
        if (notebookSelectAll) {
            text.clear();
            notebookCursor = 0;
            notebookSelectAll = false;
        } else
            text.erase(notebookCursor, next() - notebookCursor);
    }
    if (key == KEY_LEFT) {
        notebookCursor = previous();
        notebookSelectAll = false;
    }
    if (key == KEY_RIGHT) {
        notebookCursor = next();
        notebookSelectAll = false;
    }
    if (key == KEY_HOME) {
        notebookCursor = 0;
        notebookSelectAll = false;
    }
    if (key == KEY_END) {
        notebookCursor = text.size();
        notebookSelectAll = false;
    }
    if (control && key == KEY_V) {
        const char* clip = GetClipboardText();
        if (clip)
            notebookInsertText(clip);
    }
    if (key == KEY_ENTER && notebookField != 0)
        notebookInsertText("\n");
    if (text != original)
        notebookTextChanged();
}

void App::notebookInsertText(const std::string& input) {
    if (notebookField < 0)
        return;
    auto fields = notebookFields();
    auto& text = *fields[notebookField];
    const auto original = text;
    notebookCursor = std::min(notebookCursor, text.size());
    if (notebookSelectAll) {
        text.clear();
        notebookCursor = 0;
        notebookSelectAll = false;
    }
    size_t limit = notebookField == 0 ? 100 : 2000, count = 0;
    while (count < input.size()) {
        auto c = static_cast<unsigned char>(input[count]);
        size_t bytes = c < 0x80 ? 1 : (c & 0xe0) == 0xc0 ? 2 : (c & 0xf0) == 0xe0 ? 3 : 4;
        if (count + bytes > input.size() || text.size() + count + bytes > limit)
            break;
        count += bytes;
    }
    text.insert(notebookCursor, input, 0, count);
    notebookCursor += count;
    if (text != original)
        notebookTextChanged();
}

void App::updateNotebookInput() {
    bool control = IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL);
    bool shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
    const int keys[] = {KEY_ESCAPE, KEY_TAB,  KEY_A,     KEY_C,    KEY_X,   KEY_V,    KEY_BACKSPACE,
                        KEY_DELETE, KEY_LEFT, KEY_RIGHT, KEY_HOME, KEY_END, KEY_ENTER};
    for (int key : keys)
        if (IsKeyPressed(key) || IsKeyPressedRepeat(key))
            notebookKeyInput(key, control, shift);
    for (int c = GetCharPressed(); c; c = GetCharPressed()) {
        if (control || c < 32)
            continue;
        int length = 0;
        const char* utf8 = CodepointToUTF8(c, &length);
        if (utf8)
            notebookInsertText(std::string(utf8, length));
    }
}

bool App::notebookTextBox(Rectangle rect, std::string& value, int field, const char* label) {
    ui.text(label, rect.x, rect.y - 25, 19, ink, true);
    DrawRectangleRounded(rect, .06f, 4, Color{11, 20, 33, 255});
    DrawRectangleRoundedLinesEx(rect, .06f, 4, notebookField == field ? 2 : 1,
                                notebookField == field ? detectorColor : border);
    if (ui.hovered(rect) && ui.pointer.pressed) {
        notebookField = field;
        notebookCursor = value.size();
        notebookSelectAll = false;
    }
    ui.beginClip({rect.x + 6, rect.y + 4, rect.width - 12, rect.height - 8});
    // Show the newest lines while typing; the saved/exported text always contains the full field.
    std::string display = value;
    if (notebookField == field) {
        notebookCursor = std::min(notebookCursor, display.size());
        if (notebookSelectAll)
            DrawRectangleRec(rect, Fade(teal, .24f));
        display.insert(notebookCursor, "|");
        float height = ui.wrapped(display.substr(0, notebookCursor + 1), rect.x + 12, -3000, rect.width - 24, 21, ink);
        ui.wrapped(display, rect.x + 12, rect.y + 7 - std::max(0.f, height - rect.height + 21), rect.width - 24, 21,
                   ink);
    } else
        ui.wrapped(display.empty() ? "Click to write..." : display, rect.x + 12, rect.y + 7, rect.width - 24, 21,
                   display.empty() ? muted : ink);
    EndScissorMode();
    return notebookField == field;
}

void App::drawNotebook() {
    DrawRectangle(0, 72, 1280, 704, Fade(BLACK, .7f));
    DrawRectangleRounded({305, 90, 951, 669}, .025f, 8, paper);
    ui.text(notebookEditing >= 0 ? TextFormat("Observation %d", notebookEditing + 1) : "Experiment notebook",
            330, 104, 29, ink, true);
    DrawRectangleRounded({318, 141, 579, 550}, .025f, 8, panelCard);
    DrawRectangleRounded({900, 141, 332, 550}, .04f, 8, panelCard);
    DrawRectangleRec({330, 132, 901, 2}, border);
    if (ui.button({1048, 106, 92, 29}, notebookDetached ? "Dock" : "Pop out"))
        notebookDetached = !notebookDetached;
    if (ui.button({1150, 106, 80, 29}, "Close")) {
        notebookOpen = false;
        notebookField = -1;
        persistNotebook();
    }
    auto fields = notebookFields();
    notebookTextBox({330, 172, 555, 37}, *fields[0], 0, "Experiment title");
    notebookTextBox({330, 244, 555, 101}, *fields[1], 1, "Hypothesis");
    notebookTextBox({330, 382, 555, 139}, *fields[2], 2, "Notes and measurements");
    notebookTextBox({330, 558, 555, 125}, *fields[3], 3, "Conclusion");
    ui.text("Observation tools", 914, 155, 23, ink, true);
    ui.wrapped("Capture the bench for this note. Its screen stays attached when you export.", 914, 195, 290, 19,
               ink);
    if (ui.button({910, 282, 310, 37}, "Capture screen", true, notebookEditing >= 0 || notebook.entries.size() < 40)) {
        captureNotebookRequested = true;
        notebookField = -1;
    }
    if (ui.button({910, 330, 310, 37}, "Export class report")) {
        notebookExportRequested = true;
        notebookField = -1;
    }
    ui.text(TextFormat("%u / 40 observations", static_cast<unsigned>(notebook.entries.size())), 914, 386, 21,
            detectorColor, true);
    if (!notebook.entries.empty()) {
        notebookObservation = std::clamp(notebookObservation, 0, static_cast<int>(notebook.entries.size()) - 1);
        if (ui.button({910, 424, 32, 32}, "<", false, notebookObservation > 0))
            editObservation(notebookObservation - 1);
        const int firstTab = (notebookObservation / 4) * 4;
        for (int i = firstTab; i < std::min(firstTab + 4, static_cast<int>(notebook.entries.size())); ++i) {
            if (ui.button({950.f + (i - firstTab) * 58.f, 424, 50, 32}, std::to_string(i + 1),
                          notebookEditing == i))
                editObservation(i);
        }
        if (ui.button({1188, 424, 32, 32}, ">", false,
                      notebookObservation + 1 < static_cast<int>(notebook.entries.size())))
            editObservation(notebookObservation + 1);
        const auto& entry = notebook.entries[notebookObservation];
        ui.text(ui.elide(entry.title.empty() ? "Untitled observation" : entry.title, 290, 18),
                914, 474, 18, ink);
        ui.text(entry.screenshot.empty() ? "No screen captured yet" : "Screen attached", 914, 503, 17, muted);
        if (ui.button({910, 578, 96, 30}, "Delete"))
            deleteObservation(notebookObservation);
        if (ui.button({1017, 578, 96, 30}, "Clear"))
            clearObservation(notebookObservation);
    }
    if (ui.button({1124, 578, 96, 30}, "Undo", false,
                  !notebookHistory.empty() && (!notebookHistory.back().removed || notebook.entries.size() < 40)))
        undoNotebook();
    if (ui.button({910, 540, 310, 30}, "New observation", false, notebook.entries.size() < 40))
        newObservation();
    ui.text("Changes save automatically.", 914, 626, 17, muted);
    ui.text("Clear removes text; keeps the screen.", 914, 651, 16, muted);
    ui.text("Undo restores a clear or delete.", 914, 675, 16, muted);

    DrawRectangleRounded({318, 701, 914, 44}, .15f, 6, panelCard);
    ui.wrapped(notebookMessage.empty()
                   ? "Tab: next field    Ctrl+A: select all    Ctrl+V: paste"
                   : notebookMessage,
               333, 710, 880, 19, detectorColor);
}

bool App::captureNotebookEntry(RenderTexture2D texture, ExperimentEntry& entry) {
    if (!texture.id || !texture.texture.id) {
        notebookMessage = "Could not create a screenshot. Report was not exported.";
        return false;
    }
    bool open = notebookOpen, study = studyOpen;
    auto pointer = ui.pointer;
    float pixelScale = ui.pixelScale;
    ui.pixelScale = texture.texture.width / 1280.f;
    notebookOpen = studyOpen = false;
    ui.pointer = {};
    BeginTextureMode(texture);
    render();
    EndTextureMode();
    notebookOpen = open;
    studyOpen = study;
    ui.pointer = pointer;
    ui.pixelScale = pixelScale;
    Image image = LoadImageFromTexture(texture.texture);
    ImageFlipVertical(&image);
    int size = 0;
    auto png = ExportImageToMemory(image, ".png", &size);
    UnloadImage(image);
    if (!png || size <= 0) {
        notebookMessage = "Screenshot capture failed. Please try again.";
        if (png)
            MemFree(png);
        return false;
    }
    entry.title = *notebookFields()[0];
    entry.hypothesis = *notebookFields()[1];
    entry.notes = *notebookFields()[2];
    entry.conclusion = *notebookFields()[3];
    auto now = std::time(nullptr);
    char time[80]{};
    std::strftime(time, sizeof(time), "%Y-%m-%d %H:%M:%S", std::localtime(&now));
    entry.time = time;
    entry.settings = sceneSummary(scene);
    entry.sceneFile = sceneData(scene);
    entry.measurements = measurementSummary(scene);
    if (focalMarkers) {
        float wavelength = referenceWavelength(*this);
        for (size_t i = 0; i < scene.prisms.size(); ++i) {
            auto focus = lensFocalPoints(scene.prisms[i], wavelength);
            if (focus.valid)
                entry.measurements += TextFormat(
                    "Lens %u paraxial markers at %.0f nm: EFL %.2f cm; F (%.2f, %.2f) cm; F' (%.2f, %.2f) cm.\n",
                    static_cast<unsigned>(i + 1), wavelength, focus.effectiveCm, toCentimeters(focus.front.x),
                    toCentimeters(focus.front.y), toCentimeters(focus.back.x), toCentimeters(focus.back.y));
        }
    }
    if (selectedRay >= 0 && selectedRay < static_cast<int>(rays.size()))
        entry.measurements += "\nSelected interaction\n" + interactionExplanation(rays[selectedRay]);
    entry.spectrumCsv = detectorCsv(scene, readings);
    entry.screenshot = encodeBase64(png, static_cast<size_t>(size));
    MemFree(png);
    return true;
}

void App::captureObservation(RenderTexture2D texture) {
    captureNotebookRequested = false;
    const int target = notebookEditing;
    if (target < 0 && notebook.entries.size() >= 40)
        return;
    ExperimentEntry entry;
    if (!captureNotebookEntry(texture, entry))
        return;
    size_t storage = entry.screenshot.size();
    for (int i = 0; i < static_cast<int>(notebook.entries.size()); ++i)
        if (i != target)
            storage += notebook.entries[i].screenshot.size();
    if (storage > 80 * 1024 * 1024) {
        notebookMessage = "Notebook image limit reached. Export your existing observations before continuing.";
        return;
    }
    if (target >= 0) {
        notebook.entries[target] = std::move(entry);
        editObservation(target);
    } else {
        notebook.entries.push_back(std::move(entry));
        editObservation(static_cast<int>(notebook.entries.size()) - 1);
    }
    notebookMessage = "Screen attached to this note with scene settings and measurements.";
    if (library && !notebook.save(library->scenesDirectory().parent_path() / "experiments.labbook"))
        notebookMessage = "Captured in memory, but saving the notebook failed. Export the report now.";
}

bool App::exportNotebook(const std::string& path) {
    // Export only the screens explicitly attached to notes, never the live bench.
    const ExperimentEntry* selected = notebookEditing >= 0 && notebookEditing < static_cast<int>(notebook.entries.size()) ? &notebook.entries[notebookEditing] : nullptr;
    bool ok = notebook.exportHtml(std::filesystem::u8path(path), selected);
    notebookMessage = ok ? "Report exported with each note and its captured screen."
                         : "Could not write the report. Choose another location.";
    if (library)
        notebook.save(library->scenesDirectory().parent_path() / "experiments.labbook");
    return ok;
}
} // namespace lightlab
