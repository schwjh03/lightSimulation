#pragma once

#include "optics.hpp"
#include "ui.hpp"
#include "scene_library.hpp"
#include "education.hpp"
#include <memory>

namespace lightlab {
enum class Tool {
    Select,
    Mirror,
    Wall,
    Prism,
    Splitter,
    Detector,
    Laser,
    Lens,
    LaserWall,
    Ruler,
    Protractor,
    InspectRay
};
enum class Drag {
    None,
    Source,
    Direction,
    FirstEnd,
    SecondEnd,
    Surface,
    Create,
    PrismMove,
    PrismCorner,
    CreatePrism,
    CreateLaser
};

class App {
public:
    explicit App(bool testing);
    void update(float deltaTime);
    void render();
    void save();
    void saveSession();
    bool saveNamed(const std::string& path);
    bool openNamed(const std::string& path);
    void requestSelectionWindow();
    void checkpoint();
    void undo();
    void redo();
    void duplicateSelection();
    void selectRay(int index);
    void captureObservation(RenderTexture2D texture);
    bool exportNotebook(const std::string& path);
    void renderEducationWindow(bool book);
    void notebookKeyInput(int key, bool control, bool shift);
    void notebookInsertText(const std::string& input);
    void focusNotebookAt(Vector2 position);
    void persistNotebook();
    void editObservation(int index);
    void newObservation();
    void deleteObservation(int index);
    void clearObservation(int index);
    void undoNotebook();
    void notebookTextChanged();
    bool studyOpen = false, notebookOpen = false, focalMarkers = false;
    bool studyDetached = true, notebookDetached = true;
    bool captureNotebookRequested = false, notebookExportRequested = false;
    int studyTab = 0, selectedRay = -1, selectedMeasurement = -1;
    float physicsScroll = 0;
    ExperimentNotebook notebook;
    std::string notebookMessage;
    void eraseSelection();
    void eraseObject(std::uint64_t id);
    void choosePreset(Preset preset);
    void ensureSurfaceIds();
    void requestDetectorWindow(int surfaceIndex);

    Scene scene = makeScene(Preset::Room);
    Ui ui;
    Tool tool = Tool::Select;
    int selected = -2;
    int selectedPrism = -1;
    int selectedLaser = 0;
    std::vector<RaySegment> rays;
    std::vector<DetectorReading> readings;
    double backgroundTime = 0;
    std::vector<std::uint64_t> detectorWindowRequests;
    std::unique_ptr<SceneLibrary> library;
    bool saveRequested = false, saveAsRequested = false, openRequested = false;

private:
    bool testing;
    bool lensMenuOpen = false;
    LensShape lensShape = LensShape::Biconvex;
    std::string status = "Ready";
    float statusTime = 0;
    Drag drag = Drag::None;
    Vector2 anchor{};
    Vector2 sourceGrabOffset{};
    Vector2 draftEnd{};
    Surface original{};
    Prism originalPrism{};
    int prismCorner = 0;
    int laserListOffset = 0;
    double lastObjectClickTime = -1;
    std::uint64_t lastObjectClickId = 0;
    Vector2 lastObjectClickPosition{};
    bool pointerMoved = false;
    bool editCheckpoint = false;

    struct HistoryEntry {
        Scene scene;
        SceneContext context;
    };

    std::vector<HistoryEntry> history, future;
    int measurementStep = 0, measurementHandle = -1;
    bool measurementCheckpoint = false;
    Measurement measurementDraft{}, measurementOriginal{};
    Vector2 measurementAnchor{};
    int notebookField = -1, notebookObservation = -1;
    int notebookEditing = -1;
    struct NotebookAction { int index; ExperimentEntry entry; bool removed; };
    std::vector<NotebookAction> notebookHistory;
    std::vector<std::string*> notebookFields();
    size_t notebookCursor = 0;
    bool notebookSelectAll = false;
    Vector2 studyOffset{}, studyDragAnchor{};
    bool studyDragging = false;
    Rectangle studyPanelBounds() const;
    std::uint64_t raySourceId = 0;
    int rayEmission = 0, rayPath = 0;
    float rayWavelength = 0;
    void drawStudy();
    void drawStudyOverlay();
    void drawNotebook();
    bool captureNotebookEntry(RenderTexture2D texture, ExperimentEntry& entry);
    bool handleStudyInput();
    void updateNotebookInput();
    bool notebookTextBox(Rectangle rect, std::string& value, int field, const char* label);
    std::uint64_t nextSurfaceId = 1;

    void handleCanvas();
    void drawToolbar();
    void drawInspector();
    void drawCanvas();
    void drawStatus();
};

int runWindow(int argc, char** argv);
} // namespace lightlab
