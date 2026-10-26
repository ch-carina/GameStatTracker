#include "perf_monitor.h"
#include <Windows.h>
#include <d3d11.h>
#include <algorithm>
#include <timeapi.h>
#include <cstdio>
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

//---- CPU Frame Time Variables ---- 
static LONGLONG g_CpuStart = 0; // time when CPU work started
static double g_CpuSumMs = 0.0; // total cpu_ms during current display window 
static int g_CpuSample = 0; // how many frames were added together 

//---- CPU usage % ----
static int g_NumCores = 1; 
static ULONGLONG g_LastProcTime = 0; //ULONGLONG is unsigned long long 
static LONGLONG g_LastUsageTicks = 0; //QPC ticks at the last sample 
static double g_UsageTimer = 0.0; // ms since the last sample 

//FILETIME is 64-bit number split into 2 32 bit halves. Put together 

static ULONGLONG FileTimeToU64(const FILETIME& ft)
{
	ULARGE_INTEGER u; 
	u.LowPart = ft.dwLowDateTime;
	u.HighPart = ft.dwHighDateTime;
	return u.QuadPart;
}

//Total CPU time used by process so far 
static ULONGLONG GetProcessCpuTime()
{
	FILETIME creation, exit, kernel, user; 
	GetProcessTimes(GetCurrentProcess(), &creation, &exit, &kernel, &user);
	return FileTimeToU64(kernel) + FileTimeToU64(user);
}

//---- GPU timing ----
static constexpr int GPU_QUERY_FRAMES = 4; //how many frames can be "in flight" 

struct GpuQuerySet
{
	ID3D11Query* disjoint = nullptr;
	ID3D11Query* start = nullptr; 
	ID3D11Query* end = nullptr;
	bool issued = false; //sent to GPU, results are not read yet
};

static GpuQuerySet g_GpuQueries[GPU_QUERY_FRAMES];
static int g_GpuWriteIndex = 0; //slot used this frame
static bool g_GpuEnabled = false; //false if queries couldnt be created 
static double g_GpuSumMs = 0.0f; //same averaging idea as CPU 
static int g_GpuSamples = 0; 

static bool CreateGpuQueries()
{
	D3D11_QUERY_DESC desc{};
	
	for (int i = 0; i < GPU_QUERY_FRAMES;i++)
	{
		desc.Query = D3D11_QUERY_TIMESTAMP_DISJOINT;
		if (FAILED(g_pDevice->CreateQuery(&desc, &g_GpuQueries[i].disjoint))) return false; 

		desc.Query = D3D11_QUERY_TIMESTAMP; 
		if (FAILED(g_pDevice->CreateQuery(&desc, &g_GpuQueries[i].start))) return false;
		if (FAILED(g_pDevice->CreateQuery(&desc, &g_GpuQueries[i].end))) return false;
	}
	return true; 
}

static void ReleaseQuery(ID3D11Query*& q) //& to be able to set caller's pointer to nullptr 
{
	if (q)
	{
		q->Release();
		q = nullptr;
	}
}

static void GpuBegin()
{
	if (!g_GpuEnabled) return; 

	GpuQuerySet& q = g_GpuQueries[g_GpuWriteIndex];
	g_pContext->Begin(q.disjoint); //wraps the whole frame 
	g_pContext->End(q.start); // timestamps only use End(), never Begin()
}

//Read back an old query set. Never waits. Will skip if not ready 
static void GpuCollect(GpuQuerySet& q)
{
	if (!q.issued) return; //first few frames. nothing is sent yet 

	D3D11_QUERY_DATA_TIMESTAMP_DISJOINT dj; 
	if (g_pContext->GetData(q.disjoint, &dj, sizeof(dj), D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK)
	{
		return; //S_False = GPU hasn't finished that frame yet 
	}

	UINT64 t_start, t_end;
	if (g_pContext->GetData(q.start, &t_start, sizeof(t_start), D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK) return; 
	if (g_pContext->GetData(q.end, &t_end, sizeof(t_end), D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK) return;

	q.issued = false; 

	if (dj.Disjoint) return; //GPU clock changed mid-frame, so this is sample is garbage 

	double gpu_ms = (double)(t_end - t_start) * 1000.0 / (double)dj.Frequency;
	g_GpuSumMs += gpu_ms;
	g_GpuSamples++;
}

//Called at the end of the frame 
static void GpuEnd()
{
	if (!g_GpuEnabled) return; 

	GpuQuerySet& q = g_GpuQueries[g_GpuWriteIndex];
	g_pContext->End(q.end); 
	g_pContext->End(q.disjoint); 

	q.issued = true; 

	//move to next slot. Read its result before it gets reused 
	g_GpuWriteIndex = (g_GpuWriteIndex + 1) % GPU_QUERY_FRAMES;
	GpuCollect(g_GpuQueries[g_GpuWriteIndex]);
}

//---- Display/Input ----
static bool g_Visible = true; 
static void (*g_SetVSync)(bool) = nullptr; //engine's vsync function, if provided 

void PerfMonitor_SetVisible(bool visible)
{
	g_Visible = visible; 
}

bool PerfMonitor_IsVisible()
{
	return g_Visible;
}

void PerfMonitor_HandleKey(int key)
{
	if (key == VK_F1) {
		// Cycle: off -> 60 -> 30 -> off
		int target;
		if (g_TargetFPS == 0)       target = 60;
		else if (g_TargetFPS == 60) target = 30;
		else                        target = 0;

		PerfMonitor_SetTargetFPS(target);

		if (g_SetVSync) {
			g_SetVSync(target == 0);   // vsync only when uncapped
		}
	}
	else if (key == VK_F2) {
		g_Visible = !g_Visible;
	}
}

void PerfMonitor_SetVSyncCallback(void(*set_vsync)(bool))
{
	g_SetVSync = set_vsync;
}

void PerfMonitor_Initialize(ID3D11Device* device, ID3D11DeviceContext* context)
{
	g_pDevice = device;
	g_pContext = context;

	//If anything fails, GPU stat will stay at 0. Rest of program should still work 
	g_GpuEnabled = (g_pDevice && g_pContext && CreateGpuQueries());

	QueryPerformanceFrequency(&g_Frequency); //how many tics per second precision clock runs at 
	SYSTEM_INFO info; 
	GetSystemInfo(&info);
	g_NumCores = (int)info.dwNumberOfProcessors;

	//Take the first sample so the first comparison has a starting point 
	g_LastProcTime = GetProcessCpuTime();
	LARGE_INTEGER t; 
	QueryPerformanceCounter(&t);
	g_LastUsageTicks = t.QuadPart; 
	
	g_FirstFrame = true;

	timeBeginPeriod(1); // set timer resolution to 1 ms. 
}

void PerfMonitor_Finalize()
{
	timeEndPeriod(1); // restore timer resolution
	for (int i = 0; i < GPU_QUERY_FRAMES; i++) {
		ReleaseQuery(g_GpuQueries[i].disjoint);
		ReleaseQuery(g_GpuQueries[i].start);
		ReleaseQuery(g_GpuQueries[i].end);
	}
	g_GpuEnabled = false;
}

void PerfMonitor_BeginFrame()
{
	//Read clock right now 
	LARGE_INTEGER now; 
	QueryPerformanceCounter(&now);
	g_CpuStart = now.QuadPart;
	GpuBegin();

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
		
		if (g_GpuSamples > 0) 
		{
			g_Stats.gpu_ms = g_GpuSumMs / g_GpuSamples;
			g_GpuSumMs = 0.0;
			g_GpuSamples = 0;
		}
		g_Stats.gpu_load_pct = (g_Stats.frame_ms > 0.0) ? g_Stats.gpu_ms / g_Stats.frame_ms * 100.0 : 0.0;

		//1% low FPS calculation. Sort the array and take the average of the lowest 1% of frames
		double sorted[FRAME_HISTORY];
		std::copy(g_FrameTimes, g_FrameTimes + g_Count, sorted);
		//sort fastest ->slowest (smallest ms to largest ms) 
		std::sort(sorted, sorted + g_Count);

		int p99_index = (int)(0.99 * (g_Count - 1)); // 0.99 * (count-1) = index of 99% of frames

		g_Stats.fps_1pct_low = 1000.0 / sorted[p99_index]; 
		g_Stats.frame_ms_max = sorted[g_Count - 1]; // last element is the largest frame time

		if (g_CpuSample > 0) 
		{
			g_Stats.cpu_ms = g_CpuSumMs / g_CpuSample;
			g_CpuSumMs = 0.0; // start a fresh window 
			g_CpuSample = 0; 
		}
	}

	//CPU Usage % sampled every 500 ms 
	g_UsageTimer += dt_ms; 
	if (g_UsageTimer >= 500.0)
	{
		g_UsageTimer = 0.0; 

		ULONGLONG proc_now = GetProcessCpuTime(); 
		double proc_s = (double)(proc_now - g_LastProcTime) / 10000000.0; //100 ns -> secs 
		double wall_s = (double)(now.QuadPart - g_LastUsageTicks) / (double)g_Frequency.QuadPart; 

		if (wall_s > 0.0)
		{
			g_Stats.cpu_core_pct = proc_s / wall_s * 100.0; 
			g_Stats.cpu_usage_pct = proc_s / (wall_s * g_NumCores) * 100.0; 
		}

		g_LastProcTime = proc_now; 
		g_LastUsageTicks = now.QuadPart; 

	}
}

void PerfMonitor_EndCpuWork()
{
	LARGE_INTEGER now;
	QueryPerformanceCounter(&now);
	double cpu_ms = (double)(now.QuadPart - g_CpuStart) * 1000.0 
		/ (double)g_Frequency.QuadPart;
	g_CpuSumMs += cpu_ms; 
	g_CpuSample++; 

	GpuEnd();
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

std::string PerfMonitor_GetText()
{
	const PerfStats& s = g_Stats;

	//Cap Lable: off when unlimited otherwise the number 
	char cap[16];

	if (g_TargetFPS == 0)
	{
		snprintf(cap, sizeof(cap), "off");
	}
	else
	{
		snprintf(cap, sizeof(cap), "%d", g_TargetFPS);
	}

	char buf[512];
	snprintf(buf, sizeof(buf),
		"FPS: %.2f (%.2f ms)  Cap: %s\n"
		"1%% Low: %.2f  Worst: %.2f ms\n"
		"CPU: %.1f ms  Usage: %.2f%% (core %.2f%%)\n"
		"GPU: %.2f ms  Load: %.2f%%",
		s.fps_avg, s.frame_ms, cap,
		s.fps_1pct_low, s.frame_ms_max,
		s.cpu_ms, s.cpu_usage_pct, s.cpu_core_pct,
		s.gpu_ms, s.gpu_load_pct);

	return buf;
}
