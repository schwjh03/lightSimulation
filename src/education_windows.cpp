#ifdef _WIN32
#include "native_windows.hpp"
#endif
#include "education_windows.hpp"
#include "app.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
#ifndef _WIN32
#define Font X11Font
#define Window X11Window
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#undef Window
#undef Font
#endif

namespace lightlab {
namespace {
struct DesktopPanel {
    App* app = nullptr;
    bool notebook = false, dirty = true;
    Ui controls;
    Pointer input;
    RenderTexture2D texture{};
    std::vector<unsigned char> pixels;
    int width = 0, height = 0, clientWidth = 0, clientHeight = 0;
    double lastFrame = -1;
    float wheel = 0;
#ifdef _WIN32
    HWND window = nullptr;
    wchar_t highSurrogate = 0;
    HDC frameDc = nullptr;
    HBITMAP frameBitmap = nullptr;
    HGDIOBJ previousBitmap = nullptr;
    int frameWidth = 0, frameHeight = 0;
    bool frameDirty = true;
#else
    X11Window window = 0;
    Display* display = nullptr;
    Pixmap frame = 0;
    int frameWidth = 0, frameHeight = 0;
#endif

    explicit DesktopPanel(bool book) : notebook(book) { controls.load(); }

    ~DesktopPanel() {
#ifdef _WIN32
        releaseFrame();
#else
        if (frame)
            XFreePixmap(display, frame);
#endif
        controls.unload();
        UnloadRenderTexture(texture);
    }

    Rectangle crop() const { return notebook ? Rectangle{305, 90, 951, 669} : Rectangle{832, 148, 432, 552}; }

    float scale() const {
        auto r = crop();
        return std::max(.01f, std::min(clientWidth / r.width, clientHeight / r.height));
    }

    Vector2 padding() const {
        auto r = crop();
        float s = scale();
        return {(clientWidth - r.width * s) / 2, (clientHeight - r.height * s) / 2};
    }

    void mouse(int x, int y) {
        auto r = crop();
        auto pad = padding();
        float s = scale();
        input.position = {r.x + (x - pad.x) / s, r.y + (y - pad.y) / s};
        dirty = true;
    }

    void key(int key, bool control, bool shift) {
        if (notebook)
            app->notebookKeyInput(key, control, shift);
        else if (key == KEY_ESCAPE)
            app->studyOpen = false;
        else if (control && key == KEY_Z) {
            if (shift)
                app->redo();
            else
                app->undo();
        } else if (control && key == KEY_Y)
            app->redo();
        else if (control && key == KEY_D)
            app->duplicateSelection();
        dirty = true;
    }

    bool render() {
        if (clientWidth <= 0 || clientHeight <= 0)
            return false;
        if (!dirty && !input.down && GetTime() - lastFrame < .05)
            return false;
        controls.pointer = input;
        // A quick click can be pressed and released between two main frames.
        controls.pointer.down = input.down || input.pressed;
        controls.scrollDelta = wheel;
        auto bounds = crop();
        float s = scale();
        int targetWidth = std::max(1, static_cast<int>(std::round(bounds.width * s)));
        int targetHeight = std::max(1, static_cast<int>(std::round(bounds.height * s)));
        if (!texture.id || texture.texture.width != targetWidth || texture.texture.height != targetHeight) {
            if (texture.id)
                UnloadRenderTexture(texture);
            texture = LoadRenderTexture(targetWidth, targetHeight);
        }
        controls.pixelScale = s;
        controls.pixelOffset = {-bounds.x * s, -bounds.y * s};
        controls.tooltipBounds = bounds;
        std::swap(app->ui, controls);
        BeginTextureMode(texture);
        BeginMode2D({{0, 0}, {bounds.x, bounds.y}, 0, s});
        app->renderEducationWindow(notebook);
        EndMode2D();
        EndTextureMode();
        std::swap(app->ui, controls);
        input.pressed = input.released = false;
        wheel = 0;
        Image image = LoadImageFromTexture(texture.texture);
        ImageFlipVertical(&image);
        ImageFormat(&image, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
        width = image.width;
        height = image.height;
        auto data = static_cast<unsigned char*>(image.data);
        pixels.assign(data, data + width * height * 4);
        for (size_t i = 0; i < pixels.size(); i += 4)
            std::swap(pixels[i], pixels[i + 2]);
        UnloadImage(image);
        lastFrame = GetTime();
        dirty = false;
#ifdef _WIN32
        frameDirty = true;
#endif
        return true;
    }
#ifdef _WIN32
    void releaseFrame() {
        if (!frameDc)
            return;
        SelectObject(frameDc, previousBitmap);
        DeleteObject(frameBitmap);
        DeleteDC(frameDc);
        frameDc = nullptr;
        frameBitmap = nullptr;
    }

    void draw(HDC target, int targetWidth, int targetHeight) {
        if (targetWidth <= 0 || targetHeight <= 0)
            return;
        if (!frameDc || targetWidth != frameWidth || targetHeight != frameHeight) {
            releaseFrame();
            BITMAPINFO format{};
            format.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            format.bmiHeader.biWidth = targetWidth;
            format.bmiHeader.biHeight = -targetHeight;
            format.bmiHeader.biPlanes = 1;
            format.bmiHeader.biBitCount = 32;
            void* data = nullptr;
            frameBitmap = CreateDIBSection(nullptr, &format, DIB_RGB_COLORS, &data, nullptr, 0);
            if (!frameBitmap)
                return;
            frameDc = CreateCompatibleDC(nullptr);
            previousBitmap = SelectObject(frameDc, frameBitmap);
            frameWidth = targetWidth;
            frameHeight = targetHeight;
            frameDirty = true;
        }
        if (frameDirty) {
            RECT area{0, 0, targetWidth, targetHeight};
            HBRUSH background = CreateSolidBrush(RGB(18, 26, 39));
            FillRect(frameDc, &area, background);
            DeleteObject(background);
            if (!pixels.empty()) {
                BITMAPINFO bitmap{};
                bitmap.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
                bitmap.bmiHeader.biWidth = width;
                bitmap.bmiHeader.biHeight = -height;
                bitmap.bmiHeader.biPlanes = 1;
                bitmap.bmiHeader.biBitCount = 32;
                bitmap.bmiHeader.biCompression = BI_RGB;
                float s = scale();
                auto pad = padding();
                auto bounds = crop();
                SetStretchBltMode(frameDc, HALFTONE);
                SetBrushOrgEx(frameDc, 0, 0, nullptr);
                StretchDIBits(frameDc, static_cast<int>(pad.x), static_cast<int>(pad.y),
                              static_cast<int>(bounds.width * s), static_cast<int>(bounds.height * s), 0, 0, width,
                              height, pixels.data(), &bitmap, DIB_RGB_COLORS, SRCCOPY);
            }
            frameDirty = false;
        }
        // Only a complete frame reaches the visible window, including while resizing.
        BitBlt(target, 0, 0, targetWidth, targetHeight, frameDc, 0, 0, SRCCOPY);
    }
#endif
};

#ifdef _WIN32
constexpr wchar_t panelClass[] = L"LightLab2D.EducationPanel";

int notebookKey(WPARAM key) {
    switch (key) {
    case VK_LEFT:
        return KEY_LEFT;
    case VK_RIGHT:
        return KEY_RIGHT;
    case VK_HOME:
        return KEY_HOME;
    case VK_END:
        return KEY_END;
    case VK_BACK:
        return KEY_BACKSPACE;
    case VK_DELETE:
        return KEY_DELETE;
    case VK_RETURN:
        return KEY_ENTER;
    case VK_TAB:
        return KEY_TAB;
    case VK_ESCAPE:
        return KEY_ESCAPE;
    default:
        return static_cast<int>(key);
    }
}

LRESULT CALLBACK panelProcedure(HWND window, UINT message, WPARAM w, LPARAM l) {
    auto* panel = reinterpret_cast<DesktopPanel*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        panel = static_cast<DesktopPanel*>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams);
        panel->window = window;
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(panel));
    }
    if (!panel)
        return DefWindowProcW(window, message, w, l);
    switch (message) {
    case WM_SIZE:
        panel->clientWidth = LOWORD(l);
        panel->clientHeight = HIWORD(l);
        panel->dirty = true;
        panel->frameDirty = true;
        return 0;
    case WM_GETMINMAXINFO: {
        auto* bounds = reinterpret_cast<MINMAXINFO*>(l);
        UINT dpi = GetDpiForWindow(window);
        bounds->ptMinTrackSize = {MulDiv(panel->notebook ? 940 : 450, dpi, 96),
                                  MulDiv(panel->notebook ? 700 : 600, dpi, 96)};
        return 0;
    }
    case WM_DPICHANGED: {
        auto r = reinterpret_cast<RECT*>(l);
        SetWindowPos(window, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        return 0;
    }
    case WM_MOUSEMOVE:
        panel->mouse(static_cast<short>(LOWORD(l)), static_cast<short>(HIWORD(l)));
        return 0;
    case WM_MOUSEWHEEL:
        panel->wheel += static_cast<short>(HIWORD(w)) / static_cast<float>(WHEEL_DELTA);
        panel->dirty = true;
        return 0;
    case WM_LBUTTONDOWN:
        SetFocus(window);
        SetCapture(window);
        panel->mouse(static_cast<short>(LOWORD(l)), static_cast<short>(HIWORD(l)));
        panel->input.pressed = panel->input.down = true;
        if (panel->notebook)
            panel->app->focusNotebookAt(panel->input.position);
        return 0;
    case WM_LBUTTONUP:
        panel->mouse(static_cast<short>(LOWORD(l)), static_cast<short>(HIWORD(l)));
        panel->input.released = true;
        panel->input.down = false;
        ReleaseCapture();
        return 0;
    case WM_KILLFOCUS:
        panel->input.down = false;
        panel->input.released = true;
        panel->dirty = true;
        return 0;
    case WM_KEYDOWN:
        panel->key(notebookKey(w), (GetKeyState(VK_CONTROL) & 0x8000) != 0, (GetKeyState(VK_SHIFT) & 0x8000) != 0);
        return 0;
    case WM_CHAR:
        if (panel->notebook && w >= 32) {
            unsigned code = static_cast<unsigned>(w);
            if (code >= 0xd800 && code <= 0xdbff) {
                panel->highSurrogate = static_cast<wchar_t>(code);
                return 0;
            }
            if (code >= 0xdc00 && code <= 0xdfff && panel->highSurrogate)
                code = 0x10000 + ((panel->highSurrogate - 0xd800) << 10) + (code - 0xdc00);
            panel->highSurrogate = 0;
            int length = 0;
            const char* utf8 = CodepointToUTF8(static_cast<int>(code), &length);
            if (utf8)
                panel->app->notebookInsertText(std::string(utf8, length));
            panel->dirty = true;
        }
        return 0;
    case WM_SETCURSOR:
        if (LOWORD(l) == HTCLIENT) {
            SetCursor(LoadCursorW(nullptr, MAKEINTRESOURCEW(panel->controls.pointerHand ? 32649 : 32512)));
            return TRUE;
        }
        break;
    case WM_ERASEBKGND:
        return 1;
    case WM_CLOSE:
        if (panel->notebook) {
            panel->app->notebookOpen = false;
            panel->app->persistNotebook();
        } else
            panel->app->studyOpen = false;
        ShowWindow(window, SW_HIDE);
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT paint{};
        HDC dc = BeginPaint(window, &paint);
        RECT area{};
        GetClientRect(window, &area);
        panel->draw(dc, area.right, area.bottom);
        EndPaint(window, &paint);
        return 0;
    }
    case WM_PRINTCLIENT: {
        RECT area{};
        GetClientRect(window, &area);
        panel->draw(reinterpret_cast<HDC>(w), area.right, area.bottom);
        return 0;
    }
    }
    return DefWindowProcW(window, message, w, l);
}
#else
int notebookKey(KeySym key) {
    switch (key) {
    case XK_Left:
        return KEY_LEFT;
    case XK_Right:
        return KEY_RIGHT;
    case XK_Home:
        return KEY_HOME;
    case XK_End:
        return KEY_END;
    case XK_BackSpace:
        return KEY_BACKSPACE;
    case XK_Delete:
        return KEY_DELETE;
    case XK_Return:
        return KEY_ENTER;
    case XK_Tab:
    case XK_ISO_Left_Tab:
        return KEY_TAB;
    case XK_Escape:
        return KEY_ESCAPE;
    default:
        return key >= 'a' && key <= 'z' ? static_cast<int>(key - 'a' + 'A') : static_cast<int>(key);
    }
}
#endif
}

struct EducationWindows::Impl {
    void* owner;
    bool hidden;
    std::array<std::unique_ptr<DesktopPanel>, 2> panels;
#ifdef _WIN32
    std::array<RECT, 2> positions{};
#else
    Display* display = nullptr;
    Atom close;
    std::array<std::array<int, 4>, 2> positions{};
#endif
    Impl(void* parent, bool hide) : owner(parent), hidden(hide) {
#ifdef _WIN32
        WNDCLASSW klass{};
        klass.lpfnWndProc = panelProcedure;
        klass.hInstance = GetModuleHandleW(nullptr);
        klass.lpszClassName = panelClass;
        klass.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
        RegisterClassW(&klass);
#else
        display = XOpenDisplay(nullptr);
        if (display)
            close = XInternAtom(display, "WM_DELETE_WINDOW", False);
#endif
    }

    void destroy(int index) {
        auto& p = panels[index];
        if (!p)
            return;
#ifdef _WIN32
        GetWindowRect(p->window, &positions[index]);
        DestroyWindow(p->window);
#else
        XWindowAttributes bounds{};
        XGetWindowAttributes(display, p->window, &bounds);
        X11Window child;
        int x = 0, y = 0;
        XTranslateCoordinates(display, p->window, DefaultRootWindow(display), 0, 0, &x, &y, &child);
        positions[index] = {x, y, bounds.width, bounds.height};
        XDestroyWindow(display, p->window);
#endif
        p.reset();
    }

    void create(int index, App& app) {
        panels[index] = std::make_unique<DesktopPanel>(index == 1);
        auto& p = *panels[index];
        p.app = &app;
        auto crop = p.crop();
#ifdef _WIN32
        UINT dpi = GetDpiForWindow(static_cast<HWND>(owner));
        float initialScale = index ? 1.f : 1.15f;
        RECT rect{0, 0, MulDiv(static_cast<int>(crop.width * initialScale), dpi, 96),
                  MulDiv(static_cast<int>(crop.height * initialScale), dpi, 96)};
        AdjustWindowRectEx(&rect, WS_OVERLAPPEDWINDOW, FALSE, WS_EX_APPWINDOW);
        int width = rect.right - rect.left, height = rect.bottom - rect.top;
        auto old = positions[index];
        int x = 80 + index * 80, y = 80 + index * 40;
        if (old.right > old.left) {
            x = old.left;
            y = old.top;
            width = old.right - old.left;
            height = old.bottom - old.top;
        }
        // Unowned top-level windows remain usable when the bench is minimized.
        p.window =
            CreateWindowExW(WS_EX_APPWINDOW, panelClass,
                            index ? L"Experiment notebook - Light Lab 2D" : L"Study and live physics - Light Lab 2D",
                            WS_OVERLAPPEDWINDOW, x, y, width, height, nullptr, nullptr, GetModuleHandleW(nullptr), &p);
        if (!p.window) {
            panels[index].reset();
            if (index)
                app.notebookDetached = false;
            else
                app.studyDetached = false;
            return;
        }
        RECT client{};
        GetClientRect(p.window, &client);
        p.clientWidth = client.right;
        p.clientHeight = client.bottom;
        if (!hidden)
            ShowWindow(p.window, SW_SHOWNOACTIVATE);
#else
        p.display = display;
        auto old = positions[index];
        float initialScale = index ? 1.f : 1.15f;
        p.clientWidth = old[2] ? old[2] : static_cast<int>(crop.width * initialScale);
        p.clientHeight = old[3] ? old[3] : static_cast<int>(crop.height * initialScale);
        p.window =
            XCreateSimpleWindow(display, DefaultRootWindow(display), old[2] ? old[0] : 80 + index * 80,
                                old[2] ? old[1] : 80 + index * 40, p.clientWidth, p.clientHeight, 0, 0, 0x121a27);
        XStoreName(display, p.window,
                   index ? "Experiment notebook - Light Lab 2D" : "Study and live physics - Light Lab 2D");
        XSelectInput(display, p.window,
                     ExposureMask | StructureNotifyMask | PointerMotionMask | ButtonPressMask | ButtonReleaseMask |
                         KeyPressMask);
        XSetWMProtocols(display, p.window, &close, 1);
        XSizeHints hints{};
        hints.flags = PMinSize;
        hints.min_width = index ? 920 : 432;
        hints.min_height = index ? 650 : 552;
        XSetWMNormalHints(display, p.window, &hints);
        if (!hidden)
            XMapWindow(display, p.window);
#endif
    }

    void paint(DesktopPanel& panel) {
        bool changed = panel.render();
#ifdef _WIN32
        if (changed) {
            InvalidateRect(panel.window, nullptr, FALSE);
            UpdateWindow(panel.window);
        }
#else
        if (!changed)
            return;
        if (panel.clientWidth <= 0 || panel.clientHeight <= 0)
            return;
        auto pad = panel.padding();
        auto* image = XCreateImage(
            display, DefaultVisual(display, DefaultScreen(display)), DefaultDepth(display, DefaultScreen(display)),
            ZPixmap, 0, reinterpret_cast<char*>(panel.pixels.data()), panel.width, panel.height, 32, panel.width * 4);
        if (image) {
            if (!panel.frame || panel.frameWidth != panel.clientWidth || panel.frameHeight != panel.clientHeight) {
                if (panel.frame)
                    XFreePixmap(display, panel.frame);
                panel.frame = XCreatePixmap(display, panel.window, panel.clientWidth, panel.clientHeight,
                                            DefaultDepth(display, DefaultScreen(display)));
                panel.frameWidth = panel.clientWidth;
                panel.frameHeight = panel.clientHeight;
            }
            GC gc = XCreateGC(display, panel.frame, 0, nullptr);
            XSetForeground(display, gc, 0x121a27);
            XFillRectangle(display, panel.frame, gc, 0, 0, panel.clientWidth, panel.clientHeight);
            XPutImage(display, panel.frame, gc, image, 0, 0, static_cast<int>(pad.x), static_cast<int>(pad.y),
                      panel.width, panel.height);
            XCopyArea(display, panel.frame, panel.window, gc, 0, 0, panel.clientWidth, panel.clientHeight, 0, 0);
            image->data = nullptr;
            XDestroyImage(image);
            XFreeGC(display, gc);
            XFlush(display);
        }
#endif
    }
};

EducationWindows::EducationWindows(void* owner, bool hidden) : impl(std::make_unique<Impl>(owner, hidden)) {}

EducationWindows::~EducationWindows() {
    closeAll();
#ifndef _WIN32
    if (impl->display)
        XCloseDisplay(impl->display);
#endif
}

void EducationWindows::closeAll() {
    impl->destroy(0);
    impl->destroy(1);
}

void* EducationWindows::studyHandle() const {
    if (!impl->panels[0])
        return nullptr;
#ifdef _WIN32
    return impl->panels[0]->window;
#else
    return reinterpret_cast<void*>(impl->panels[0]->window);
#endif
}

void* EducationWindows::notebookHandle() const {
    if (!impl->panels[1])
        return nullptr;
#ifdef _WIN32
    return impl->panels[1]->window;
#else
    return reinterpret_cast<void*>(impl->panels[1]->window);
#endif
}

void* EducationWindows::dialogOwner(void* fallback) const {
    return notebookHandle() ? notebookHandle() : fallback;
}

void EducationWindows::update(App& app) {
#ifndef _WIN32
    if (!impl->display) {
        app.studyDetached = app.notebookDetached = false;
        return;
    }
    while (XPending(impl->display)) {
        XEvent event{};
        XNextEvent(impl->display, &event);
        for (auto& holder : impl->panels)
            if (holder && holder->window == event.xany.window) {
                auto& p = *holder;
                if (event.type == ClientMessage && static_cast<Atom>(event.xclient.data.l[0]) == impl->close) {
                    if (p.notebook) {
                        app.notebookOpen = false;
                        app.persistNotebook();
                    } else
                        app.studyOpen = false;
                } else if (event.type == ConfigureNotify) {
                    p.clientWidth = event.xconfigure.width;
                    p.clientHeight = event.xconfigure.height;
                    p.dirty = true;
                } else if (event.type == MotionNotify)
                    p.mouse(event.xmotion.x, event.xmotion.y);
                else if (event.type == ButtonPress &&
                         (event.xbutton.button == Button4 || event.xbutton.button == Button5)) {
                    p.wheel += event.xbutton.button == Button4 ? 1 : -1;
                    p.dirty = true;
                } else if (event.type == ButtonPress && event.xbutton.button == Button1) {
                    p.mouse(event.xbutton.x, event.xbutton.y);
                    p.input.pressed = p.input.down = true;
                    if (p.notebook)
                        app.focusNotebookAt(p.input.position);
                } else if (event.type == ButtonRelease && event.xbutton.button == Button1) {
                    p.mouse(event.xbutton.x, event.xbutton.y);
                    p.input.released = true;
                    p.input.down = false;
                } else if (event.type == KeyPress) {
                    char text[64]{};
                    KeySym key;
                    int n = XLookupString(&event.xkey, text, sizeof(text), &key, nullptr);
                    bool control = (event.xkey.state & ControlMask) != 0;
                    p.key(notebookKey(key), control, (event.xkey.state & ShiftMask) != 0);
                    if (p.notebook && !control && n > 0 && static_cast<unsigned char>(text[0]) >= 32)
                        app.notebookInsertText(std::string(text, n));
                }
            }
    }
#endif
    for (int i = 0; i < 2; ++i) {
        bool open = i ? app.notebookOpen && app.notebookDetached : app.studyOpen && app.studyDetached;
        if (!open) {
            impl->destroy(i);
            continue;
        }
        if (!impl->panels[i])
            impl->create(i, app);
        if (impl->panels[i])
            impl->paint(*impl->panels[i]);
    }
}
}
