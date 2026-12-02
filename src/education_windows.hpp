#pragma once
#include <memory>

namespace lightlab {
class App;

class EducationWindows {
public:
    explicit EducationWindows(void* owner, bool hidden);
    ~EducationWindows();
    void update(App& app);
    void closeAll();
    void* studyHandle() const;
    void* notebookHandle() const;
    void* dialogOwner(void* fallback) const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
}
