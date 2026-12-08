#ifdef _WIN32
#include "native_windows.hpp"
#endif
#include "education.hpp"
#include "raymath.h"
#include <algorithm>
#include <cmath>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <limits>

namespace lightlab {
float measuredAngle(Vector2 vertex, Vector2 first, Vector2 second) {
    auto a = Vector2Subtract(first, vertex), b = Vector2Subtract(second, vertex);
    if (Vector2Length(a) < .001f || Vector2Length(b) < .001f)
        return std::numeric_limits<float>::quiet_NaN();
    return std::acos(std::clamp(Vector2DotProduct(Vector2Normalize(a), Vector2Normalize(b)), -1.f, 1.f)) * RAD2DEG;
}

FocalPoints lensFocalPoints(const Prism& lens, float wavelength) {
    FocalPoints result;
    float f = paraxialFocalLengthCm(lens, wavelength);
    if (!std::isfinite(f) || lens.lens == LensShape::Prism)
        return result;
    auto radii = lensRadiiCm(lens);
    float n = objectIndex(wavelength, lens), t = toCentimeters(lensThickness(lens));
    float phi1 = (n - 1) / radii[0], phi2 = (1 - n) / radii[1];
    result.valid = true;
    result.effectiveCm = f;
    result.frontCm = -(1 - t * phi2 / n) * f;
    result.backCm = (1 - t * phi1 / n) * f;
    Vector2 axis{std::cos(lens.angle * DEG2RAD), std::sin(lens.angle * DEG2RAD)};
    result.front = Vector2Add(lens.center, Vector2Scale(axis, fromCentimeters(-t / 2 + result.frontCm)));
    result.back = Vector2Add(lens.center, Vector2Scale(axis, fromCentimeters(t / 2 + result.backCm)));
    return result;
}

std::string interactionExplanation(const RaySegment& ray) {
    std::ostringstream out;
    out << std::fixed << std::setprecision(2);
    auto direction = Vector2Normalize(Vector2Subtract(ray.end, ray.start));
    float incident = std::acos(std::clamp(-Vector2DotProduct(direction, ray.normal), 0.f, 1.f)) * RAD2DEG;
    out << "Incident angle: " << incident << " deg.\n";
    switch (ray.event) {
    case RayEvent::Refract: {
        float transmitted = std::acos(std::clamp(-Vector2DotProduct(ray.outgoing, ray.normal), 0.f, 1.f)) * RAD2DEG;
        out << "Refraction at " << ray.wavelength << " nm. Angles are measured from the surface normal.\n"
            << "n1 sin(theta1) = n2 sin(theta2)\n"
            << ray.fromIndex << " x sin(" << incident << " deg) = " << ray.toIndex << " x sin(" << transmitted
            << " deg)\n"
            << "theta2 = asin((n1/n2) sin(theta1)) = " << transmitted << " deg.\n"
            << (ray.toIndex > ray.fromIndex   ? "Entering a higher index bends the ray toward the normal."
                : ray.toIndex < ray.fromIndex ? "Entering a lower index bends the ray away from the normal."
                                              : "Equal indices leave the direction unchanged.")
            << "\nFresnel reflected share: " << 100 * ray.reflectance << " percent.";
        break;
    }
    case RayEvent::TotalInternalReflection:
        out << "Total internal reflection.\n(n1/n2) sin(theta1) is greater than 1, so no real refracted angle exists.\n"
            << "n1 = " << ray.fromIndex << ", n2 = " << ray.toIndex << ", theta1 = " << incident << " deg.\n"
            << "Critical angle = asin(n2/n1) = "
            << std::asin(std::clamp(ray.toIndex / ray.fromIndex, 0.f, 1.f)) * RAD2DEG << " deg.\n"
            << "The reflected angle equals the incident angle.";
        break;
    case RayEvent::Mirror:
        out << "Mirror reflection.\ntheta reflected = theta incident = " << incident << " deg.\n"
            << "The normal bisects the incoming and reflected directions.\nThis mirror retains 82 percent of incident "
               "power.";
        break;
    case RayEvent::Splitter:
        out << "Beam splitting.\nReflected power = incident power x " << ray.reflectance << ".\n"
            << "Transmitted power = incident power x " << 1 - ray.reflectance << ".\n"
            << "The reflected angle is " << incident << " deg. The transmitted ray keeps its direction.";
        break;
    case RayEvent::Detector:
        out << "Detector absorption.\nThe ray stops here and contributes to this detector's wavelength spectrum.\n"
            << "Received share of all sources: " << ray.power * 100 << " percent.";
        break;
    case RayEvent::Absorb:
        out << "Wall absorption.\nThe wall stops the ray. No reflected or transmitted branch is created.";
        break;
    default:
        out << "The ray leaves the optical bench.\nTracing stops at the workspace boundary.";
        break;
    }
    if (ray.limited)
        out << "\nThe configured reflection limit stops further tracing at this interaction.";
    return out.str();
}

std::vector<int> rayAncestors(const std::vector<RaySegment>& rays, int selected) {
    std::vector<int> result;
    while (selected >= 0 && selected < static_cast<int>(rays.size()) && result.size() < 256) {
        result.push_back(selected);
        int parent = rays[selected].parent;
        if (parent >= selected)
            break;
        selected = parent;
    }
    std::reverse(result.begin(), result.end());
    return result;
}

std::vector<int> rayChildren(const std::vector<RaySegment>& rays, int selected) {
    std::vector<int> result;
    if (selected < 0)
        return result;
    for (int i = selected + 1; i < static_cast<int>(rays.size()); ++i)
        if (rays[i].parent == selected)
            result.push_back(i);
    return result;
}

namespace {
std::string html(const std::string& text) {
    std::string result;
    for (char c : text) {
        if (c == '&')
            result += "&amp;";
        else if (c == '<')
            result += "&lt;";
        else if (c == '>')
            result += "&gt;";
        else if (c == '"')
            result += "&quot;";
        else
            result += c;
    }
    return result;
}

bool replace(const std::filesystem::path& temporary, const std::filesystem::path& path) {
#ifdef _WIN32
    return MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
    std::error_code error;
    std::filesystem::rename(temporary, path, error);
    return !error;
#endif
}
}

std::string encodeBase64(const unsigned char* bytes, size_t count) {
    const char* alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string result;
    result.reserve((count + 2) / 3 * 4);
    for (size_t i = 0; i < count; i += 3) {
        unsigned value = unsigned(bytes[i]) << 16;
        if (i + 1 < count)
            value |= unsigned(bytes[i + 1]) << 8;
        if (i + 2 < count)
            value |= bytes[i + 2];
        result += alphabet[(value >> 18) & 63];
        result += alphabet[(value >> 12) & 63];
        result += i + 1 < count ? alphabet[(value >> 6) & 63] : '=';
        result += i + 2 < count ? alphabet[value & 63] : '=';
    }
    return result;
}

std::string sceneSummary(const Scene& scene) {
    std::ostringstream out;
    out << std::fixed << std::setprecision(2);
    for (size_t i = 0; i < scene.lasers.size(); ++i) {
        const auto& e = scene.lasers[i];
        out << "Source " << i + 1 << ": " << emitterSpectrumLabel(e) << ", position " << toCentimeters(e.position.x)
            << ", " << toCentimeters(e.position.y) << " cm; direction " << e.angle << " deg; spread " << e.spread
            << " deg; rays " << e.rayCount << "; reflections " << e.bounces << "; mode "
            << (e.mode == EmitterMode::Wall    ? "laser wall"
                : e.mode == EmitterMode::Point ? "point"
                                               : "beam")
            << "; sweep " << (e.sweep ? "on" : "off") << "; wall width " << toCentimeters(e.width) << " cm.\n";
    }
    for (size_t i = 0; i < scene.prisms.size(); ++i) {
        const auto& p = scene.prisms[i];
        out << "Glass " << i + 1 << ": " << lensName(p.lens) << ", " << glassName(p.glass) << "; n at 589 nm "
            << objectIndex(589, p) << "; center " << toCentimeters(p.center.x) << ", " << toCentimeters(p.center.y)
            << " cm; radius " << toCentimeters(p.radius) << " cm; rotation " << p.angle << " deg; apex " << p.apex
            << " deg; flipped " << (p.flipped ? "yes" : "no");
        if (p.lens != LensShape::Prism)
            out << "; center thickness " << toCentimeters(lensThickness(p)) << " cm";
        out << ".\n";
    }
    for (size_t i = 0; i < scene.surfaces.size(); ++i) {
        const auto& s = scene.surfaces[i];
        out << materialName(s.material) << " " << i + 1 << ": length " << toCentimeters(surfaceLength(s))
            << " cm; from (" << toCentimeters(s.start.x) << ", " << toCentimeters(s.start.y) << ") to ("
            << toCentimeters(s.end.x) << ", " << toCentimeters(s.end.y) << ") cm";
        if (s.material == Material::Splitter)
            out << "; reflected share " << s.reflectivity;
        out << ".\n";
    }
    out << "Partial glass reflections: " << (scene.partialReflections ? "on" : "off") << ".\n";
    return out.str();
}

std::string measurementSummary(const Scene& scene) {
    std::ostringstream out;
    out << std::fixed << std::setprecision(2);
    for (size_t i = 0; i < scene.measurements.size(); ++i) {
        const auto& m = scene.measurements[i];
        out << (m.kind == MeasureKind::Ruler ? "Ruler " : "Protractor ") << i + 1 << ": ";
        if (m.kind == MeasureKind::Ruler)
            out << toCentimeters(Vector2Distance(m.a, m.b)) << " cm";
        else {
            float angle = measuredAngle(m.a, m.b, m.c);
            if (std::isfinite(angle))
                out << angle << " deg";
            else
                out << "undefined (separate the arms)";
        }
        out << ".\n";
    }
    return out.str();
}

std::string detectorCsv(const Scene& scene, const std::vector<DetectorReading>& readings) {
    std::ostringstream out;
    out << "detector,wavelength_nm,share_of_total_source_power\n" << std::setprecision(9);
    for (size_t i = 0; i < readings.size() && i < scene.surfaces.size(); ++i)
        if (scene.surfaces[i].material == Material::Detector) {
            if (readings[i].spectrum.empty())
                out << i + 1 << ",,0\n";
            for (const auto& band : readings[i].spectrum)
                out << i + 1 << ',' << band.wavelength << ',' << band.weight << '\n';
        }
    return out.str();
}

bool ExperimentNotebook::save(const std::filesystem::path& path) const {
    auto temporary = path;
    temporary += ".tmp";
    std::ofstream file(temporary, std::ios::binary);
    file << "LIGHT_LAB_NOTEBOOK 1\n"
         << std::quoted(title) << '\n'
         << std::quoted(hypothesis) << '\n'
         << std::quoted(notes) << '\n'
         << std::quoted(conclusion) << '\n'
         << entries.size() << '\n';
    for (const auto& e : entries)
        file << std::quoted(e.title) << '\n'
             << std::quoted(e.hypothesis) << '\n'
             << std::quoted(e.notes) << '\n'
             << std::quoted(e.conclusion) << '\n'
             << std::quoted(e.time) << '\n'
             << std::quoted(e.settings) << '\n'
             << std::quoted(e.sceneFile) << '\n'
             << std::quoted(e.measurements) << '\n'
             << std::quoted(e.spectrumCsv) << '\n'
             << std::quoted(e.screenshot) << '\n';
    file.close();
    if (!file)
        return false;
    return replace(temporary, path);
}

bool ExperimentNotebook::load(const std::filesystem::path& path) {
    std::error_code error;
    auto bytes = std::filesystem::file_size(path, error);
    if (error || bytes > 96 * 1024 * 1024)
        return false;
    std::ifstream file(path, std::ios::binary);
    ExperimentNotebook loaded;
    std::string magic;
    int version;
    size_t count;
    if (!(file >> magic >> version) || magic != "LIGHT_LAB_NOTEBOOK" || version != 1 ||
        !(file >> std::quoted(loaded.title) >> std::quoted(loaded.hypothesis) >> std::quoted(loaded.notes) >>
          std::quoted(loaded.conclusion) >> count) ||
        count > 40)
        return false;
    for (size_t i = 0; i < count; ++i) {
        ExperimentEntry e;
        if (!(file >> std::quoted(e.title) >> std::quoted(e.hypothesis) >> std::quoted(e.notes) >>
              std::quoted(e.conclusion) >> std::quoted(e.time) >> std::quoted(e.settings) >> std::quoted(e.sceneFile) >>
              std::quoted(e.measurements) >> std::quoted(e.spectrumCsv) >> std::quoted(e.screenshot)))
            return false;
        loaded.entries.push_back(std::move(e));
    }
    *this = std::move(loaded);
    return true;
}

bool ExperimentNotebook::exportHtml(const std::filesystem::path& path, const ExperimentEntry* selected) const {
    const auto& reportTitle = selected ? selected->title : title;
    const auto& reportHypothesis = selected ? selected->hypothesis : hypothesis;
    const auto& reportNotes = selected ? selected->notes : notes;
    const auto& reportConclusion = selected ? selected->conclusion : conclusion;
    auto temporary = path;
    temporary += ".tmp";
    std::ofstream file(temporary, std::ios::binary);
    file << "<!doctype html><html lang='en'><meta charset='utf-8'><title>Light Lab experiment report</title>"
         << "<style>body{font:16px/1.5 system-ui,sans-serif;max-width:1000px;margin:40px auto;padding:0 "
            "24px;color:#172b3a}"
         << "h1,h2,h3{line-height:1.2}article{margin:40px 0;padding-top:20px;border-top:1px solid #ccd4db}"
         << "img{width:100%;height:auto}pre,p.notes{white-space:pre-wrap;overflow-wrap:anywhere}pre{font-size:13px}"
         << "@media "
            "print{body{margin:0;font-size:11pt}article{break-before:page}img{max-height:140mm;object-fit:contain}a{"
            "color:inherit}}"
         << "</style><h1>" << html(reportTitle) << "</h1><p>Light Lab 2D experiment report</p>"
         << "<h2>Hypothesis</h2><p class='notes'>" << html(reportHypothesis)
         << "</p><h2>Notes and measurements</h2><p class='notes'>" << html(reportNotes)
         << "</p><h2>Conclusion</h2><p class='notes'>" << html(reportConclusion) << "</p>";
    auto writeEntry = [&](const ExperimentEntry& e, const std::string& heading, const std::string& stem) {
        auto dataLink = [&](const std::string& data, const char* type, const std::string& filename, const char* label) {
            file << "<a download='" << filename << "' href='data:" << type << ";base64,"
                 << encodeBase64(reinterpret_cast<const unsigned char*>(data.data()), data.size()) << "'>" << label
                 << "</a> ";
        };
        file << "<article><h2>" << html(heading) << ": " << html(e.title) << "</h2><p>" << html(e.time)
             << "</p>";
        if (!e.screenshot.empty())
            file << "<img alt='Captured optical bench' src='data:image/png;base64," << e.screenshot << "'>";
        for (auto item : {std::pair<const char*, const std::string&>{"Hypothesis", e.hypothesis},
                          {"Notes", e.notes},
                          {"Conclusion", e.conclusion},
                          {"Measurements and ray explanation", e.measurements},
                          {"Settings", e.settings}})
            file << "<h3>" << item.first << "</h3><p class='notes'>" << html(item.second) << "</p>";
        file << "<h3>Detector readings</h3><pre>" << html(e.spectrumCsv) << "</pre>";
        dataLink(e.spectrumCsv, "text/csv", stem + ".csv", "Download detector CSV");
        dataLink(e.sceneFile, "text/plain", stem + ".lightscene",
                 "Download captured scene");
        file << "</article>";
    };

    size_t number = 0;
    for (const auto& entry : entries) {
        ++number;
        writeEntry(entry, "Observation " + std::to_string(number), "observation-" + std::to_string(number));
    }
    file << "<footer>Sampled geometric optics. Focal markers are paraxial predictions for an isolated lens in air. "
         << "Detector power is relative to all sources. Weak branches and paths beyond the tracing limits are omitted. "
         << "Open this report in a browser and choose Print to save a PDF.</footer></html>";
    file.close();
    return file && replace(temporary, path);
}
} // namespace lightlab
