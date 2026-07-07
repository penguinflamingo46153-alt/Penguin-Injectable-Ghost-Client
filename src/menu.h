#pragma once
#include <windows.h>
#include "imgui.h"

namespace Config {
    extern bool menuOpen;

    extern bool killAuraEnabled;
    extern bool antiKbEnabled;
    extern bool safeWalkEnabled;
    extern int safeWalkMode;
    extern bool safeWalkAutoClick;
    extern float safeWalkClickDelay;
    extern float breezilySlowdown;

    extern bool wTapEnabled;
    extern bool autoCritEnabled;
    extern bool blockHitEnabled;
    extern float blockHitChance;
    extern float minCps;
    extern float maxCps;
    extern float rotationSpeed;
    extern float attackAngle;
    extern float baseReach;
    extern float reachVariance;

    extern bool antiBotEnabled;
    extern bool autoClickerEnabled;
    extern bool acLeftClick;
    extern bool acRightClick;
    extern float acMinCps;
    extern float acMaxCps;
    extern bool acButterfly;
    extern bool acBreakBlocks;
    extern bool acJitter;

    extern float kbHumanErrorChance;
    extern float kbReductionBase;
    extern float kbReductionVariance;
    extern float kbVerticalMultiplier;

    extern int killAuraKey;
    extern int safeWalkKey;
    extern int antiBotKey;
    extern int autoClickerKey;
    extern int antiKbKey;
}

namespace Menu {
    void Initialize(HWND hwnd);
    void Shutdown();
    void Render();
}

