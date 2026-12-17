#ifndef UNICODE
#define UNICODE
#endif

#include <windows.h>
#include <d2d1.h>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "d2d1.lib")

bool running = true;

LARGE_INTEGER freq, prevTime;

ID2D1Factory *pFactory = nullptr;
ID2D1HwndRenderTarget *pRenderTarget = nullptr;
ID2D1SolidColorBrush *pRedBrush = nullptr;

float x = 300.0f;
float y = 225.0f;
float speed = 256.0f;

template <typename T> void SafeRelease(T **ppT) {
    if (*ppT != nullptr) {
        (*ppT)->Release();
        *ppT = nullptr;
    }
}

HRESULT CreateGraphicsResources(HWND hwnd) {
    HRESULT hResult = S_OK;
    if (pRenderTarget == nullptr) {
        RECT rc;
        GetClientRect(hwnd, &rc);
        D2D1_SIZE_U size = D2D1::SizeU(rc.right - rc.left, rc.bottom - rc.top);

        hResult = pFactory->CreateHwndRenderTarget(
            D2D1::RenderTargetProperties(),
            D2D1::HwndRenderTargetProperties(hwnd, size),
            &pRenderTarget
        );

        if (SUCCEEDED(hResult)) {
            hResult = pRenderTarget->CreateSolidColorBrush(
                D2D1::ColorF(D2D1::ColorF::Red),
                &pRedBrush
            );
        }
    }
    return hResult;
}

void DiscardGraphicsResources() {
    SafeRelease(&pRedBrush);
    SafeRelease(&pRenderTarget);
}

void Paint(HWND hwnd) {
    HRESULT hResult = CreateGraphicsResources(hwnd);
    if (FAILED(hResult)) {
        return;
    }
    pRenderTarget->BeginDraw();

    pRenderTarget->Clear(D2D1::ColorF(D2D1::ColorF::White));

    D2D1_RECT_F box = D2D1::RectF(x - 8.0f, y - 8.0f, x + 8.0f, y + 8.0f);
    pRenderTarget->FillRectangle(&box, pRedBrush);

    hResult = pRenderTarget->EndDraw();

    if (hResult == D2DERR_RECREATE_TARGET) {
        DiscardGraphicsResources();
    }
}

void Update(HWND hwnd) {
    if (!running) {
        return;
    }

    LARGE_INTEGER currTime;
    QueryPerformanceCounter(&currTime);
    float elapsed = (float)(currTime.QuadPart - prevTime.QuadPart) / freq.QuadPart;
    prevTime = currTime;

    if (GetForegroundWindow() == hwnd) {
        if (GetAsyncKeyState('W') & 0x8000) y -= speed * elapsed;
        if (GetAsyncKeyState('S') & 0x8000) y += speed * elapsed;
        if (GetAsyncKeyState('D') & 0x8000) x += speed * elapsed;
        if (GetAsyncKeyState('A') & 0x8000) x -= speed * elapsed;
    }
}

LRESULT CALLBACK WindowProc(
    HWND hwnd,
    UINT uMsg,
    WPARAM wParam,
    LPARAM lParam
) {
    switch (uMsg) {
        case WM_SIZE: {
            if (wParam == SIZE_RESTORED) {
                QueryPerformanceCounter(&prevTime);
            }
            if (pRenderTarget != nullptr) {
                int width = LOWORD(lParam);
                int height = HIWORD(lParam);
                pRenderTarget->Resize(D2D1::SizeU(width, height));
            }
            return 0;
        }

        case WM_ENTERSIZEMOVE: {
            running = false;
            return 0;
        }

        case WM_EXITSIZEMOVE: {
            QueryPerformanceCounter(&prevTime);
            running = true;
            return 0;
        }

        case WM_PAINT: {
            ValidateRect(hwnd, nullptr);
            return 0;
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

    const wchar_t CLASS_NAME[] = L"Direct2D Sample Class";

    WNDCLASS wc = {};
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = CLASS_NAME;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);

    if (!RegisterClass(&wc)) {
        return 0;
    }

    HWND hwnd = CreateWindowEx(
        0,
        CLASS_NAME,
        L"Direct2D Sample",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        600,
        450,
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
            if (IsIconic(hwnd)) {
                Sleep(10);
                continue;
            }
            Update(hwnd);
            Paint(hwnd);
        }
    }

    return (int)msg.wParam;
}