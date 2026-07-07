#pragma once
#include <Windows.h>
#include <jni.h>

typedef BOOL(WINAPI* twglSwapBuffers)(HDC hDc);

extern JavaVM* g_jvm;
extern jobject g_PlayerGlobalRef;

extern twglSwapBuffers oSwapBuffers;
extern WNDPROC oWndProc;
extern HWND g_hWnd;

BOOL WINAPI hkSwapBuffers(HDC hDc);
LRESULT WINAPI hkWndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
