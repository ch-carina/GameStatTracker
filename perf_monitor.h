#ifndef PERF_MONITOR_H
#define PERF_MONITOR_H


#include "direct3d.h"
#include <d3d11.h>

struct ID3D11Device;         // forward declarations: "these types exist,
struct ID3D11DeviceContext;


struct PerfStats {
    double fps_avg;        // average FPS over the window
    double frame_ms;       // average frame time
};


void PerfMonitor_Initialize(ID3D11Device* device, ID3D11DeviceContext* context);
void PerfMonitor_Finalize();
void PerfMonitor_BeginFrame();    // very top of the frame
void PerfMonitor_EndCpuWork();    // right before Present()
const PerfStats& PerfMonitor_GetStats();

void PerfMonitor_SetTargetFPS(int fps); // Set the target FPS for the performance monitor
int PerfMonitor_GetTargetFPS(); // Get the target FPS for the performance monitor
void PerfMonitor_WaitForNextFrame(); // Wait for the next frame to maintain the target FPS

#endif // PERF_MONITOR_H