#include <SDKDDKVer.h>
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <combaseapi.h>

#include <algorithm>
#include <iomanip>
#include <sstream>
#include <string>

#include "config.h"
#include "application.h"
#include "direct3d.h"
#include "debug_text.h"
#include "perf_monitor.h"
#include "system_timer.h"



static constexpr char WINDOW_CLASS[] = "GameWindow";
static constexpr char TITLE[] = "game";


LRESULT CALLBACK WndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);


int APIENTRY WinMain(_In_ HINSTANCE hInstance, _In_opt_ HINSTANCE /*hPrevInstance*/, _In_ LPSTR /*lpCmdLine*/, _In_ int nCmdShow) {

	(void)CoInitializeEx(nullptr, COINIT_MULTITHREADED);
	SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

	//Window Class�̓o�^
	WNDCLASSEX wcex{};

	wcex.cbSize = sizeof(WNDCLASSEX);
	wcex.style = CS_HREDRAW | CS_VREDRAW;
	wcex.lpfnWndProc = WndProc;
	wcex.hInstance = hInstance;
	wcex.hIcon = LoadIcon(hInstance, IDI_APPLICATION);
	wcex.hCursor = LoadCursor(nullptr, IDC_ARROW);
	wcex.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
	wcex.lpszMenuName = nullptr;
	wcex.lpszClassName = WINDOW_CLASS;
	wcex.hIconSm = LoadIcon(wcex.hInstance, IDI_APPLICATION);

	RegisterClassEx(&wcex);


	RECT window_rect{
		.left = 0, .top = 0, .right = SCREEN_WIDTH, .bottom = SCREEN_HEIGHT
	};

	constexpr DWORD WINDOW_STYLE = WS_OVERLAPPEDWINDOW & ~(WS_THICKFRAME | WS_MAXIMIZEBOX);

	AdjustWindowRect(&window_rect, WINDOW_STYLE, FALSE);

	const int window_width{ window_rect.right - window_rect.left };
	const int window_height{ window_rect.bottom - window_rect.top };

	const int desktop_width = GetSystemMetrics(SM_CXSCREEN);
	const int desktop_height = GetSystemMetrics(SM_CYSCREEN);

	const int window_x = std::max((desktop_width - window_width) / 2, 0);
	const int window_y = std::max((desktop_height - window_height) / 2, 0);

	//Main Window�̍쐬

	HWND hWnd = CreateWindow(
		WINDOW_CLASS,
		TITLE,
		WINDOW_STYLE,
		window_x, window_y,
		window_width, window_height,
		nullptr,
		nullptr,
		hInstance,
		nullptr);


	//Initializing Direct3D
	if (Application_Initialize(hWnd)) 
	{
#ifdef _DEBUG // if a debug build , create a debug text object for displaying FPS and other debug information
		hal::DebugText debug_text(
			Direct3D_GetDevice(),
			Direct3D_GetContext(),
			L"sixtyfour-Regular_ascii_512.png",
			SCREEN_WIDTH, SCREEN_HEIGHT);
#endif

		//Updating Window
		ShowWindow(hWnd, nCmdShow);
		UpdateWindow(hWnd);

		SystemTimer_Initialize();
		LimitThreadAffinityToCurrentProc(); // 実行スレッドを固定してタイマーの誤差を防ぐ
		SystemTimer_Start();
		PerfMonitor_Initialize(Direct3D_GetDevice(), Direct3D_GetContext());
		PerfMonitor_SetVSyncCallback(Direct3D_SetVSync);
		// FPS表示 からの追加: 計測用変数
		double elapsed_time = 0.0; // 1フレームの経過時間（秒）

		double fixed_time_accumulator = 0.0;
		constexpr double FIXED_DELTA_TIME = 1.0 / 60.0; // 60 FPS
		// Message Loop

		MSG msg{};

		do {
			if (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
				TranslateMessage(&msg);
				DispatchMessage(&msg);
			}
			else
			{
				PerfMonitor_BeginFrame();
				// FPS表示 からの追加: 前回のフレームからの経過時間（秒）を取得
				elapsed_time = SystemTimer_GetElapsedTime();
				if (elapsed_time > 0.1f)
				{
					elapsed_time = 0.1f;
				}

				Application_Update((float)elapsed_time);

				fixed_time_accumulator += elapsed_time;
				int update_count = 0;
				//happens ever 1/60 seconds, 60 times per second
				while (fixed_time_accumulator >= FIXED_DELTA_TIME && update_count < 5)
				{
					fixed_time_accumulator -= FIXED_DELTA_TIME;
					Application_FixedUpdate();
					update_count++;
				}

				Direct3D_Begin();
				Application_Draw();
				//ゲームの処理
#ifdef _DEBUG
				debug_text.Clear();
				if (PerfMonitor_IsVisible()) {
					debug_text.SetText(PerfMonitor_GetText().c_str());
					debug_text.Draw();
				}
#endif
				PerfMonitor_EndCpuWork();
				Direct3D_Present();
				PerfMonitor_WaitForNextFrame();
			}
		} while (msg.message != WM_QUIT);
		PerfMonitor_Finalize();
	}
	Application_Finalize();

	return 0;
}

// Window Procedure
LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam) {


	switch (message) {
	case WM_CLOSE:
		if (MessageBox(hWnd, "    Are you sure you want to quit?\n    Unsaved progress will be lost.", "Confirmation", MB_OKCANCEL | MB_DEFBUTTON2 | MB_ICONEXCLAMATION) == IDOK) {
			DestroyWindow(hWnd);
		}
		break;
	case WM_DESTROY:
		PostQuitMessage(0);
		break;
	case WM_KEYDOWN:
		if (wParam == VK_ESCAPE) {
			SendMessage(hWnd, WM_CLOSE, 0, 0);
		}
		PerfMonitor_HandleKey((int)wParam);
		break;
	default:
		return DefWindowProc(hWnd, message, wParam, lParam);
	}
	return 0;
}