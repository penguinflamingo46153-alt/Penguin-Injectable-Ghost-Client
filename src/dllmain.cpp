#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <iostream>
#include <jni.h>
#include "MinHook.h"
#include "Hooks.h"
#include "menu.h"

using namespace std;

void MainThread(HMODULE hModule)
{
    OutputDebugStringA("[+] MainThread started.");

    HMODULE hJvm = GetModuleHandleA("jvm.dll");
    if (hJvm != nullptr)
    {
        typedef jint(JNICALL* GetCreatedJavaVMs_t)(JavaVM**, jsize, jsize*);
        GetCreatedJavaVMs_t pGetCreatedJavaVMs = (GetCreatedJavaVMs_t)GetProcAddress(hJvm, "JNI_GetCreatedJavaVMs");

        if (pGetCreatedJavaVMs != nullptr)
        {
            jsize count = 0;
            pGetCreatedJavaVMs(&g_jvm, 1, &count);
            OutputDebugStringA("[+] JavaVM pointer secured.");
        }
    }

    if (MH_Initialize() == MH_OK)
    {
        HMODULE hOpenGL = GetModuleHandleA("opengl32.dll");
        if (hOpenGL != nullptr)
        {
            void* pSwapBuffers = (void*)GetProcAddress(hOpenGL, "wglSwapBuffers");
            if (pSwapBuffers != nullptr)
            {
                MH_CreateHook(pSwapBuffers, &hkSwapBuffers, reinterpret_cast<void**>(&oSwapBuffers));
                MH_EnableHook(pSwapBuffers);
                OutputDebugStringA("[+] Hook enabled! Waiting for the game to render...");
            }
        }
    }

    while (!GetAsyncKeyState(VK_END))
    {
        Sleep(100);
    }

    if (g_hWnd != nullptr && oWndProc != nullptr) {
        SetWindowLongPtr(g_hWnd, GWLP_WNDPROC, (LONG_PTR)oWndProc);
    }

    MH_DisableHook(MH_ALL_HOOKS);

    Sleep(1000);

    Menu::Shutdown();

    MH_Uninitialize();

    if (g_jvm != nullptr) {
        g_jvm->DetachCurrentThread();
    }

    OutputDebugStringA("[!] Detaching...");
    FreeLibraryAndExitThread(hModule, 0);
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD  ul_reason_for_call, LPVOID lpReserved)
{
    if (ul_reason_for_call == DLL_PROCESS_ATTACH)
    {
        DisableThreadLibraryCalls(hModule);
        CreateThread(nullptr, 0, (LPTHREAD_START_ROUTINE)MainThread, hModule, 0, nullptr);
    }
    return TRUE;
}