#pragma once
#include "optics.hpp"
#include <filesystem>

namespace lightlab {
float measuredAngle(Vector2 vertex, Vector2 first, Vector2 second);

struct FocalPoints {
    bool valid = false;
    Vector2 front{}, back{};
    float effectiveCm = 0, frontCm = 0, backCm = 0;
};

FocalPoints lensFocalPoints(const Prism& lens, float wavelength);
std::string interactionExplanation(const RaySegment& ray);
std::vector<int> rayAncestors(const std::vector<RaySegment>& rays, int selected);
std::vector<int> rayChildren(const std::vector<RaySegment>& rays, int selected);

struct ExperimentEntry {
    std::string title, hypothesis, notes, conclusion, time;
    std::string settings, sceneFile, measurements, spectrumCsv, screenshot;
};

struct ExperimentNotebook {
    std::string title = "My optics experiment", hypothesis, notes, conclusion;
    std::vector<ExperimentEntry> entries;
    bool save(const std::filesystem::path& path) const;
    bool load(const std::filesystem::path& path);
    bool exportHtml(const std::filesystem::path& path, const ExperimentEntry* selected = nullptr) const;
};

std::string encodeBase64(const unsigned char* bytes, size_t count);
std::string sceneSummary(const Scene& scene);
std::string measurementSummary(const Scene& scene);
std::string detectorCsv(const Scene& scene, const std::vector<DetectorReading>& readings);
} // namespace lightlab
