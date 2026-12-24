#ifndef UNICODE
#define UNICODE
#endif

#include <windows.h>
#include <d2d1.h>
#include <string>
#include <optional>
#include <cmath>

#pragma comment(linker, "/SUBSYSTEM:WINDOWS")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "d2d1.lib")

bool isActive = true;
bool isSizeMove = false;
bool isMenuLoop = false;

LARGE_INTEGER freq, prevTime;

ID2D1Factory *pFactory = nullptr;
ID2D1HwndRenderTarget *pRenderTarget = nullptr;
ID2D1SolidColorBrush *pBrush = nullptr;

constexpr float DEFAULT_WIDTH = 600.0f;
constexpr float DEFAULT_HEIGHT = 450.0f;

constexpr float PLAYER_SIZE = 30.0f;
constexpr float TILE_SIZE = 60.0f;

constexpr int MAP_COLS = 8;//x
constexpr int MAP_ROWS = 8;//y

const std::string MAZE_MAP[MAP_ROWS] = {
    "########",
    "#.#....#",
    "#.#.##.#",
    "#.#.#..#",
    "#.#.#.##",
    "#.#.#.##",
    "#...#..#",
    "########"
};

float x = 1.5f * TILE_SIZE;
float y = 1.5f * TILE_SIZE;
float speed = 256.0f;

struct Rect {
    float minX;
    float minY;
    float maxX;
    float maxY;

    static Rect FromCenter(float cx, float cy, float width, float height) {
        return {
            cx - (width / 2.0f),
            cy - (height / 2.0f),
            cx + (width / 2.0f),
            cy + (height / 2.0f)
        };
    }

    bool Intersects(const Rect &other) const {
        return (minX < other.maxX) && (maxX > other.minX) && (minY < other.maxY) && (maxY > other.minY);
    }
};

std::optional<Rect> GetCollidingWall(const Rect &playerRect) {
    int leftTile = static_cast<int>(std::floor(playerRect.minX / TILE_SIZE));
    int rightTile = static_cast<int>(std::ceil(playerRect.maxX / TILE_SIZE));
    int topTile = static_cast<int>(std::floor(playerRect.minY / TILE_SIZE));
    int bottomTile = static_cast<int>(std::ceil(playerRect.maxY / TILE_SIZE));

    for (int row = topTile; row <= bottomTile; row++) {
        for (int col = leftTile; col <= rightTile; col++) {
            if (row < 0 || row >= MAP_ROWS || col < 0 || col >= MAP_COLS || MAZE_MAP[row][col] != '#') {
                continue;
            }

            Rect wallRect = {
                col * TILE_SIZE,
                row * TILE_SIZE,
                (col + 1) * TILE_SIZE,
                (row + 1) * TILE_SIZE
            };

            if (playerRect.Intersects(wallRect)) {
                return wallRect;
            }
        }
    }

    return std::nullopt;
}

template <typename T> void SafeRelease(T **ppT) {
    if (*ppT != nullptr) {
        (*ppT)->Release();
        *ppT = nullptr;
    }
}

void DiscardGraphicsResources() {
    SafeRelease(&pBrush);
    SafeRelease(&pRenderTarget);
}

bool CanRun() {
    return isActive && !isSizeMove && !isMenuLoop;
}

HRESULT CreateGraphicsResources(HWND hwnd) {
    HRESULT hResult = S_OK;
    if (pRenderTarget == nullptr) {
        RECT rc;
        GetClientRect(hwnd, &rc);
        D2D1_SIZE_U size = D2D1::SizeU(rc.right - rc.left, rc.bottom - rc.top);

        UINT dpi = GetDpiForWindow(hwnd);
        D2D1_RENDER_TARGET_PROPERTIES rtProps = D2D1::RenderTargetProperties(
            D2D1_RENDER_TARGET_TYPE_DEFAULT,
            D2D1::PixelFormat(),
            static_cast<float>(dpi),
            static_cast<float>(dpi)
        );

        hResult = pFactory->CreateHwndRenderTarget(
            rtProps,
            D2D1::HwndRenderTargetProperties(hwnd, size),
            &pRenderTarget
        );

        if (SUCCEEDED(hResult)) {
            hResult = pRenderTarget->CreateSolidColorBrush(
                D2D1::ColorF(D2D1::ColorF::Red),
                &pBrush
            );
        }

        if (FAILED(hResult)) {
            DiscardGraphicsResources();
        }
    }
    return hResult;
}

void Paint(HWND hwnd) {
    HRESULT hResult = CreateGraphicsResources(hwnd);
    if (FAILED(hResult)) {
        return;
    }

    if (pRenderTarget->CheckWindowState() & D2D1_WINDOW_STATE_OCCLUDED) {
        return;
    }

    pRenderTarget->BeginDraw();

    pRenderTarget->Clear(D2D1::ColorF(D2D1::ColorF::White));

    D2D1_SIZE_F rtSize = pRenderTarget->GetSize();
    float offsetX = (rtSize.width / 2) - x;
    float offsetY = (rtSize.height / 2) - y;
    pRenderTarget->SetTransform(D2D1::Matrix3x2F::Translation(offsetX, offsetY));

    pBrush->SetColor(D2D1::ColorF(D2D1::ColorF::Blue));
    for (int row = 0; row < MAP_ROWS; row++) {
        for (int col = 0; col < MAP_COLS; col++) {
            if (MAZE_MAP[row][col] == '#') {
                D2D1_RECT_F wallRect = D2D1::RectF(
                    col * TILE_SIZE,
                    row * TILE_SIZE,
                    (col + 1) * TILE_SIZE,
                    (row + 1) * TILE_SIZE
                );
                pRenderTarget->FillRectangle(&wallRect, pBrush);
            }
        }
    }

    pBrush->SetColor(D2D1::ColorF(D2D1::ColorF::Red));
    D2D1_RECT_F box = D2D1::RectF(
        x - (PLAYER_SIZE / 2.0f),
        y - (PLAYER_SIZE / 2.0f),
        x + (PLAYER_SIZE / 2.0f),
        y + (PLAYER_SIZE / 2.0f)
    );
    pRenderTarget->FillRectangle(&box, pBrush);

    pRenderTarget->SetTransform(D2D1::Matrix3x2F::Identity());

    hResult = pRenderTarget->EndDraw();

    if (hResult == D2DERR_RECREATE_TARGET) {
        DiscardGraphicsResources();
    }
}

void Update(HWND hwnd) {
    if (!CanRun()) {
        return;
    }

    LARGE_INTEGER currTime;
    QueryPerformanceCounter(&currTime);
    float elapsed = (float)(currTime.QuadPart - prevTime.QuadPart) / freq.QuadPart;
    prevTime = currTime;

    if (elapsed > 0.05f) {
        elapsed = 0.05f;
    }

    if (GetForegroundWindow() == hwnd) {
        float dx = 0.0f;
        float dy = 0.0f;
        if (GetAsyncKeyState('S') & 0x8000) dy += 1;
        if (GetAsyncKeyState('W') & 0x8000) dy -= 1;
        if (GetAsyncKeyState('D') & 0x8000) dx += 1;
        if (GetAsyncKeyState('A') & 0x8000) dx -= 1;

        const float length = std::sqrt(dx * dx + dy * dy);
        if (length != 0.0f) {
            dx /= length;
            dy /= length;
        }

        float halfSize = PLAYER_SIZE / 2.0f;

        x += dx * speed * elapsed;
        if (const std::optional<Rect> hitWall = GetCollidingWall(Rect::FromCenter(x, y, PLAYER_SIZE, PLAYER_SIZE)); hitWall.has_value()) {
            if (dx > 0.0f) {
                x = (hitWall->minX) - halfSize;
            } else if (dx < 0.0f) {
                x = (hitWall->maxX) + halfSize;
            }
        }

        y += dy * speed * elapsed;
        if (const std::optional<Rect> hitWall = GetCollidingWall(Rect::FromCenter(x, y, PLAYER_SIZE, PLAYER_SIZE)); hitWall.has_value()) {
            if (dy > 0.0f) {
                y = (hitWall->minY) - halfSize;
            } else if (dy < 0.0f) {
                y = (hitWall->maxY) + halfSize;
            }
        }
    }
}

LRESULT CALLBACK WindowProc (
    HWND hwnd,
    UINT uMsg,
    WPARAM wParam,
    LPARAM lParam
) {
    switch (uMsg) {
        case WM_ENTERSIZEMOVE: {
            isSizeMove = true;
            return 0;
        }
        case WM_EXITSIZEMOVE: {
            QueryPerformanceCounter(&prevTime);
            isSizeMove = false;
            return 0;
        }

        case WM_ENTERMENULOOP: {
            isMenuLoop = true;
            return 0;
        }
        case WM_EXITMENULOOP: {
            QueryPerformanceCounter(&prevTime);
            isMenuLoop = false;
            return 0;
        }

        case WM_ACTIVATE: {
            if (LOWORD(wParam) == WA_INACTIVE) {
                isActive = false;
            } else {
                QueryPerformanceCounter(&prevTime);
                isActive = true;
            }
            return 0;
        }

        case WM_CAPTURECHANGED: {
            QueryPerformanceCounter(&prevTime);
            return 0;
        }

        case WM_DPICHANGED: {
            UINT dpi = HIWORD(wParam);
            if (pRenderTarget != nullptr) {
                pRenderTarget->SetDpi(static_cast<float>(dpi), static_cast<float>(dpi));
            }
            RECT* const prcNewWindow = reinterpret_cast<RECT*>(lParam);
            SetWindowPos(
                hwnd,
                nullptr,
                prcNewWindow->left,
                prcNewWindow->top,
                prcNewWindow->right - prcNewWindow->left,
                prcNewWindow->bottom - prcNewWindow->top,
                SWP_NOZORDER | SWP_NOACTIVATE
            );
            return 0;
        }

        case WM_SIZE: {
            if (wParam == SIZE_RESTORED) {
                QueryPerformanceCounter(&prevTime);
            }
            if (pRenderTarget != nullptr) {
                if (wParam != SIZE_MINIMIZED) {
                    int width = LOWORD(lParam);
                    int height = HIWORD(lParam);
                    pRenderTarget->Resize(D2D1::SizeU(width, height));
                }
            }
            return 0;
        }

        case WM_PAINT: {
            PAINTSTRUCT ps;
            BeginPaint(hwnd, &ps);
            Paint(hwnd);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_ERASEBKGND: {
            return 1;
        }

        case WM_DESTROY: {
            DiscardGraphicsResources();
            SafeRelease(&pFactory);
            PostQuitMessage(0);
            return 0;
        }
    }
    return DefWindowProc(hwnd, uMsg, wParam, lParam);
}

int WINAPI wWinMain(
    HINSTANCE hInstance,
    HINSTANCE,
    PWSTR,
    int nCmdShow
) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &pFactory))) {
        return 0;
    }

    const wchar_t CLASS_NAME[] = L"Maze Class";

    WNDCLASS wc = {};
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = CLASS_NAME;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);

    if (!RegisterClass(&wc)) {
        return 0;
    }

    UINT initialDpi = GetDpiForSystem();
    RECT rc = {
        0,
        0,
        static_cast<LONG>(DEFAULT_WIDTH * initialDpi / 96.0f),
        static_cast<LONG>(DEFAULT_HEIGHT * initialDpi / 96.0f)
    };
    AdjustWindowRectExForDpi(&rc, WS_OVERLAPPEDWINDOW, FALSE, 0, initialDpi);

    HWND hwnd = CreateWindowEx(
        0,
        CLASS_NAME,
        L"Maze",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        rc.right - rc.left,
        rc.bottom - rc.top,
        nullptr,
        nullptr,
        hInstance,
        nullptr
    );

    if (hwnd == nullptr) {
        return 0;
    }

    ShowWindow(hwnd, nCmdShow);

    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&prevTime);

    MSG msg = {};
    while (msg.message != WM_QUIT) {
        if (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        } else {
            if (IsIconic(hwnd) || !CanRun()) {
                Sleep(10);
                continue;
            }
            Update(hwnd);
            Paint(hwnd);
        }
    }

    return (int)msg.wParam;
}
