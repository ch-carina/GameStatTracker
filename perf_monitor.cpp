#include "perf_monitor.h"
#include <Windows.h>
#include <d3d11.h>
#include <algorithm>
#include <timeapi.h>
#pragma comment (lib, "winmm.lib")  // for timeBeginPeriod

// --- D3D (used later for GPU timing) ---
static ID3D11Device* g_pDevice = nullptr;
static ID3D11DeviceContext* g_pContext = nullptr;

// ---- Clock ----- 
static LARGE_INTEGER g_Frequency{};
static LARGE_INTEGER g_LastFrameStart{};
static bool g_FirstFrame{ true };

// ---- Ring buffer for FPS calculation ----
static constexpr int FRAME_HISTORY = 600; // remember last 600 frames (10 secs at 60FPS)
static double g_FrameTimes[FRAME_HISTORY]{};
static int g_Index = 0; //where to write next frame time
static int g_Count = 0; //how many frames have been recorded so far
static double g_Sum = 0.0; //running total of everything in buffer

//---- Output ----
static double g_DisplayTimer = 0.0; // number only refresh 4x per sec
static PerfStats g_Stats{};

//---- Frame Limiter ----
static int g_TargetFPS = 0; // start with 0. can change this 
static LONGLONG g_NextFrameTime = 0; // time when next frame should start

void PerfMonitor_Initialize(ID3D11Device* device, ID3D11DeviceContext* context)
{
	g_pDevice = device;
	g_pContext = context;

	QueryPerformanceFrequency(&g_Frequency); //how many tics per second precision clock runs at 
	g_FirstFrame = true;

	timeBeginPeriod(1); // set timer resolution to 1 ms. 
}

void PerfMonitor_Finalize()
{
	timeEndPeriod(1); // restore timer resolution
}

void PerfMonitor_BeginFrame()
{
	//Read clock right now 
	LARGE_INTEGER now; 
	QueryPerformanceCounter(&now);

	//First frame. currently no previous frame to compare to. Just store the time and return
	if (g_FirstFrame)
	{
		g_LastFrameStart = now;
		g_FirstFrame = false;
		return;
	}

	//Frame time = (ticks now -ticks last frame) / ticks per second
	LONGLONG ticks = now.QuadPart - g_LastFrameStart.QuadPart;
	double dt_ms = (double)ticks * 1000.0 / (double)g_Frequency.QuadPart;
	g_LastFrameStart = now;

	//Ring Buffer: drops the oldest frame time, adds the new one, and updates the sum
	g_Sum -= g_FrameTimes[g_Index];
	g_FrameTimes[g_Index] = dt_ms;
	g_Sum += dt_ms;
	g_Index = (g_Index + 1) % FRAME_HISTORY;
	if (g_Count < FRAME_HISTORY)
	{
		g_Count++;
	}


	//Only update the displayed numbers every 250 ms so they're readable
	g_DisplayTimer += dt_ms;
	if (g_DisplayTimer >= 250.0) {
		g_DisplayTimer = 0.0;

		double avg_ms = g_Sum / g_Count;   // average the TIMES...
		g_Stats.frame_ms = avg_ms;
		g_Stats.fps_avg = 1000.0 / avg_ms; // ...THEN convert to FPS

		//1% low FPS calculation. Sort the array and take the average of the lowest 1% of frames
		double sorted[FRAME_HISTORY];
		std::copy(g_FrameTimes, g_FrameTimes + g_Count, sorted);
		//sort fastest ->slowest (smallest ms to largest ms) 
		std::sort(sorted, sorted + g_Count);

		int p99_index = (int)(0.99 * (g_Count - 1)); // 0.99 * (count-1) = index of 99% of frames

		g_Stats.fps_1pct_low = 1000.0 / sorted[p99_index]; 
		g_Stats.frame_ms_max = sorted[g_Count - 1]; // last element is the largest frame time
	}
}

void PerfMonitor_EndCpuWork()
{
}

const PerfStats& PerfMonitor_GetStats()
{
	return g_Stats; 
}

void PerfMonitor_SetTargetFPS(int fps)
{
	g_TargetFPS = fps;
	g_NextFrameTime = 0; // forces a fresh start on the next wait 
}

int PerfMonitor_GetTargetFPS()
{
	return g_TargetFPS;
}

void PerfMonitor_WaitForNextFrame()
{
	if (g_TargetFPS <= 0)
	{
		return; // no limit
	}
	
	LONGLONG frame_ticks = g_Frequency.QuadPart / g_TargetFPS;

	LARGE_INTEGER now;
	QueryPerformanceCounter(&now);
	
	//First time changing target start schedule at this point 
	if (g_NextFrameTime == 0)
	{
		g_NextFrameTime = now.QuadPart;
	}

	//Move the deadline forward by 1 frame 
	g_NextFrameTime += frame_ticks;

	//Past dead line dont wait 
	if (now.QuadPart >= g_NextFrameTime)
	{
		//More than a whole frame late. Reset the next frame time to now so loop doesnt get stuck
		if (now.QuadPart - g_NextFrameTime > frame_ticks)
		{
			g_NextFrameTime = now.QuadPart;
		}
		return;
	}

	//Wait until deadline. Sleep for 1 ms at a time to avoid busy waiting

	while(true)
	{
		QueryPerformanceCounter(&now);
		LONGLONG remaining = g_NextFrameTime - now.QuadPart;
		if (remaining <= 0)
		{
			break; // time to go 
		}
		

		double remaining_ms = (double)remaining * 1000.0 / (double)g_Frequency.QuadPart;
		if (remaining_ms>2.0f)
		{
			Sleep(1);
		}
		//else will loop again
	}
}
