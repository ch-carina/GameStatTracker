/*-------------------------------------------------------------------------
   HEADER COMMENT
   
   Performance Monitor [perf_monitor.h]
   FPS / 1% low / CPU time & usage / GPU time & load, plus a frame limiter.
   Memory Information added
   Requirements: Windows, Direct3D 11. No other dependencies.

   INSTALL
   1. Add perf_monitor.h and perf_monitor.cpp to the project.
   2. After the D3D device is created:
          PerfMonitor_Initialize(device, context);
          PerfMonitor_SetVSyncCallback(YourSetVSyncFunction);  // optional
   3. In the game loop:
          PerfMonitor_BeginFrame();        // first line of the frame
          ... update / draw ...
          PerfMonitor_EndCpuWork();        // right before Present()
          Present();
          PerfMonitor_WaitForNextFrame();  // right after Present()
   4. In the window procedure, inside WM_KEYDOWN:
          PerfMonitor_HandleKey((int)wParam);
   5. Draw PerfMonitor_GetText() with any text renderer
      (check PerfMonitor_IsVisible() first).
   6. Before the D3D device is released:
          PerfMonitor_Finalize();

   KEYS   F1 = cycle frame cap (off / 60 / 30)    F2 = show / hide
                                                 Author: Carina Chao
                                                    Date: 2026/10/26
 --------------------------------------------------------------------------*/
#ifndef PERF_MONITOR_H
#define PERF_MONITOR_H

#include <string>

struct ID3D11Device;         // forward declarations: "these types exist,
struct ID3D11DeviceContext;


struct PerfStats {
    double fps_avg;        // average FPS over the window
    double frame_ms;       // average frame time
    double fps_1pct_low; // 1% low FPS - look for stutters 
    double frame_ms_max; // the single worst frame in the window 
   
    double cpu_ms; //time spent in Update + Draw (before Present) 
    double cpu_usage_pct; // % of the whole machine 
    double cpu_core_pct; //% of one core 

    double gpu_ms; //GPU time spent on the frame 
    double gpu_load_pct; //gpu_ms/frame_ms 

    double ram_working_mb; //physical ram being used 
    double ram_private_mb; // memory committed by this process 
    double vram_used_mb; //video memory in use 
    double vram_budget_mb; // how much video memory the OS will allow to be used 
};

void PerfMonitor_SetVisible(bool visible);
bool PerfMonitor_IsVisible();
void PerfMonitor_HandleKey(int key);
void PerfMonitor_SetVSyncCallback(void (*set_vsync)(bool));

void PerfMonitor_Initialize(ID3D11Device* device, ID3D11DeviceContext* context);
void PerfMonitor_Finalize();
void PerfMonitor_BeginFrame();    // very top of the frame
void PerfMonitor_EndCpuWork();    // right before Present()
const PerfStats& PerfMonitor_GetStats();

void PerfMonitor_SetTargetFPS(int fps); // Set the target FPS for the performance monitor
int PerfMonitor_GetTargetFPS(); // Get the target FPS for the performance monitor
void PerfMonitor_WaitForNextFrame(); // Wait for the next frame to maintain the target FPS

std::string PerfMonitor_GetText();

void PerfMonitor_StartRecording();
void PerfMonitor_EndRecording();
bool PerfMonitor_IsRecording();
#endif // PERF_MONITOR_H