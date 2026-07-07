#pragma once
#include <Windows.h>

bool ImGui_Init(HWND hWnd);
void ImGui_Shutdown();
void ImGui_NewFrame();
void ImGui_Render();
LRESULT CALLBACK ImGui_WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
