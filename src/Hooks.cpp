#include "Hooks.h"
#include "MinHook.h"
#include <iostream>
#include <cmath>
#include <algorithm>
#include <cstdlib>
#include <vector>
#include <map>

#include <string>
#include <GL/gl.h>

#ifndef GL_CURRENT_PROGRAM
#define GL_CURRENT_PROGRAM             0x8B8D
#endif
#ifndef GL_TEXTURE_BINDING_2D
#define GL_TEXTURE_BINDING_2D          0x8069
#endif
#ifndef GL_ACTIVE_TEXTURE
#define GL_ACTIVE_TEXTURE              0x84E0
#endif
#ifndef GL_ARRAY_BUFFER_BINDING
#define GL_ARRAY_BUFFER_BINDING        0x8894
#endif
#ifndef GL_ELEMENT_ARRAY_BUFFER_BINDING
#define GL_ELEMENT_ARRAY_BUFFER_BINDING 0x8895
#endif
#ifndef GL_VERTEX_ARRAY_BINDING
#define GL_VERTEX_ARRAY_BINDING        0x85B5
#endif
#ifndef GL_BLEND_SRC
#define GL_BLEND_SRC                   0x0BE1
#endif
#ifndef GL_BLEND_DST
#define GL_BLEND_DST                   0x0BE0
#endif
#ifndef GL_SCISSOR_BOX
#define GL_SCISSOR_BOX                 0x0C10
#endif
#ifndef GL_TEXTURE_2D
#define GL_TEXTURE_2D                  0x0DE1
#endif
#ifndef GL_ARRAY_BUFFER
#define GL_ARRAY_BUFFER                0x8892
#endif
#ifndef GL_ELEMENT_ARRAY_BUFFER
#define GL_ELEMENT_ARRAY_BUFFER        0x8893
#endif

#include "menu.h"
#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_opengl2.h"

typedef void (APIENTRY* PFN_glActiveTexture)(GLenum);
typedef void (APIENTRY* PFN_glUseProgram)(GLuint);
typedef void (APIENTRY* PFN_glBindBuffer)(GLenum, GLuint);
typedef void (APIENTRY* PFN_glBindVertexArray)(GLuint);

static PFN_glActiveTexture glActiveTexture = nullptr;
static PFN_glUseProgram glUseProgram = nullptr;
static PFN_glBindBuffer glBindBuffer = nullptr;
static PFN_glBindVertexArray glBindVertexArray = nullptr;

#include <GL/gl.h>
#pragma comment(lib, "opengl32.lib")

#define PI 3.14159265358979323846

using namespace std;

JavaVM* g_jvm = nullptr;
jobject g_PlayerGlobalRef = nullptr;

twglSwapBuffers oSwapBuffers = nullptr;
WNDPROC oWndProc = nullptr;
HWND g_hWnd = nullptr;

extern LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

static float RandomFloat(float minValue, float maxValue)
{
    if (maxValue <= minValue) {
        return minValue;
    }

    return minValue + (static_cast<float>(rand()) / static_cast<float>(RAND_MAX)) * (maxValue - minValue);
}

static float ClampFloat(float value, float minValue, float maxValue)
{
    return (std::max)(minValue, (std::min)(value, maxValue));
}

static float WrapAngle(float angle)
{
    while (angle > 180.0f) angle -= 360.0f;
    while (angle < -180.0f) angle += 360.0f;
    return angle;
}

static ULONGLONG GetRandomAttackDelay()
{
    float minCps = ClampFloat(Config::minCps, 1.0f, 30.0f);
    float maxCps = ClampFloat(Config::maxCps, minCps, 30.0f);
    float cps = RandomFloat(minCps, maxCps);

    return static_cast<ULONGLONG>(1000.0f / cps);
}

static bool ClearJniException(JNIEnv* env)
{
    if (env != nullptr && env->ExceptionCheck()) {
        env->ExceptionClear();
        return true;
    }

    return false;
}

static jclass LoadMinecraftClass(JNIEnv* env, jobject classLoader, jmethodID loadClass, const char* name)
{
    if (env == nullptr || classLoader == nullptr || loadClass == nullptr || name == nullptr) {
        return nullptr;
    }

    jstring className = env->NewStringUTF(name);
    if (className == nullptr) {
        ClearJniException(env);
        return nullptr;
    }

    jclass result = (jclass)env->CallObjectMethod(classLoader, loadClass, className);
    env->DeleteLocalRef(className);

    if (ClearJniException(env)) {
        return nullptr;
    }

    return result;
}

LRESULT WINAPI hkWndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    if (Config::menuOpen && ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam))
        return true;

    return CallWindowProc(oWndProc, hWnd, msg, wParam, lParam);
}

BOOL WINAPI hkSwapBuffers(HDC hDc)
{
    static int lastPlayerHurtTime = 0;
    static bool bFirstTime = true;
    static bool bLastMenuKeyState = false;
    static bool randomSeeded = false;

    static jfieldID onGroundField = nullptr;
    static jfieldID moveForwardField = nullptr;
    static jfieldID attackTimeField = nullptr;
    static jfieldID sprintingField = nullptr;
    static jobject g_mcObject = nullptr;
    static jfieldID posXField = nullptr;
    static jfieldID posYField = nullptr;
    static jfieldID posZField = nullptr;
    static jfieldID motionYField = nullptr;
    static jfieldID motionZField = nullptr;
    static jfieldID motionXField = nullptr;
    static jfieldID PlayerField = nullptr;
    static jfieldID WorldField = nullptr;
    static jfieldID playerListField = nullptr;
    static jfieldID playerControllerField = nullptr;
    static jfieldID yawField = nullptr;
    static jfieldID pitchField = nullptr;
    static jfieldID hurtTimeField = nullptr;
    static jfieldID deathTimeField = nullptr;

    static jmethodID listSizeMethod = nullptr;
    static jmethodID listGetMethod = nullptr;
    static jmethodID attackMethod = nullptr;
    static jmethodID swingMethod = nullptr;
    static jmethodID canBeSeenMethod = nullptr;
    static jmethodID rightClickMethod = nullptr;
    static jmethodID setKeyBindStateMethod = nullptr;
    static jmethodID isAirBlockMethod = nullptr;
    static jmethodID blockPosCtor = nullptr;
    static jmethodID blockPosGetXMethod = nullptr;
    static jmethodID blockPosGetYMethod = nullptr;
    static jmethodID blockPosGetZMethod = nullptr;
    static jmethodID movingObjectGetBlockPosMethod = nullptr;
    static jmethodID enumOrdinalMethod = nullptr;
    static jmethodID getHeldItemMethod = nullptr;
    static jmethodID itemStackGetItemMethod = nullptr;
    static jmethodID keyboardIsKeyDownMethod = nullptr;
    static jfieldID objectMouseOverField = nullptr;
    static jfieldID movingObjectSideHitField = nullptr;
    static jfieldID leftClickCounterField = nullptr;
    static jmethodID clickMouseMethod = nullptr;
    static jfieldID curBlockDamageMPField = nullptr;
    static jfieldID typeOfHitField = nullptr;
    static jfieldID entityHitField = nullptr;
    static jmethodID getNetHandlerMethod = nullptr;
    static jmethodID getPlayerInfoMapMethod = nullptr;
    static jmethodID collectionToArrayMethod = nullptr;
    static jmethodID networkPlayerInfoGetProfileMethod = nullptr;
    static jmethodID gameProfileGetNameMethod = nullptr;
    static jmethodID entityGetNameMethod = nullptr;
    static jclass keyBindingClass = nullptr;
    static jclass blockPosClass = nullptr;
    static jclass itemBlockClass = nullptr;
    static jclass keyboardClass = nullptr;
    static int sneakKeyCode = 0;
    static int attackKeyCode = 0;
    static int useItemKeyCode = 0;
    static jmethodID onPressedMethod = nullptr;
    static jfieldID keyBindAttackField = nullptr;
    static jfieldID keyBindUseItemField = nullptr;

    JNIEnv* env = nullptr;
    static bool threadAttached = false;

    if (!randomSeeded) {
        srand(static_cast<unsigned int>(GetTickCount()));
        randomSeeded = true;
    }
    
    if (g_jvm != nullptr) {
        if (!threadAttached) {
            if (g_jvm->AttachCurrentThread((void**)&env, nullptr) == JNI_OK) {
                threadAttached = true;
            }
        } else {
            g_jvm->GetEnv((void**)&env, JNI_VERSION_1_6);
        }
    }

    if (env != nullptr)
    {
        if (bFirstTime)
        {
            jclass threadClass = env->FindClass("java/lang/Thread");
            jmethodID getCurrentThread = env->GetStaticMethodID(threadClass, "currentThread", "()Ljava/lang/Thread;");
            jobject currentThread = env->CallStaticObjectMethod(threadClass, getCurrentThread);

            jmethodID getContextClassLoader = env->GetMethodID(threadClass, "getContextClassLoader", "()Ljava/lang/ClassLoader;");
            jobject classLoader = env->CallObjectMethod(currentThread, getContextClassLoader);

            jclass classLoaderClass = env->FindClass("java/lang/ClassLoader");
            jmethodID loadClass = env->GetMethodID(classLoaderClass, "loadClass", "(Ljava/lang/String;)Ljava/lang/Class;");

            jstring className = env->NewStringUTF("net.minecraft.client.Minecraft");
            jclass mcClass = (jclass)env->CallObjectMethod(classLoader, loadClass, className);

            jfieldID mcField = env->GetStaticFieldID(mcClass, "field_71432_P", "Lnet/minecraft/client/Minecraft;");
            jobject localMc = env->GetStaticObjectField(mcClass, mcField);
            g_mcObject = env->NewGlobalRef(localMc);

            PlayerField = env->GetFieldID(mcClass, "field_71439_g", "Lnet/minecraft/client/entity/EntityPlayerSP;");
            WorldField = env->GetFieldID(mcClass, "field_71441_e", "Lnet/minecraft/client/multiplayer/WorldClient;");
            playerControllerField = env->GetFieldID(mcClass, "field_71442_b", "Lnet/minecraft/client/multiplayer/PlayerControllerMP;");

            jstring entityClassName = env->NewStringUTF("net.minecraft.entity.Entity");
            jclass entityClass = (jclass)env->CallObjectMethod(classLoader, loadClass, entityClassName);

            posXField = env->GetFieldID(entityClass, "field_70165_t", "D");
            posYField = env->GetFieldID(entityClass, "field_70163_u", "D");
            posZField = env->GetFieldID(entityClass, "field_70161_v", "D");
            motionYField = env->GetFieldID(entityClass, "field_70181_x", "D");
            motionXField = env->GetFieldID(entityClass, "field_70159_w", "D");
            motionZField = env->GetFieldID(entityClass, "field_70179_y", "D");

            yawField = env->GetFieldID(entityClass, "field_70177_z", "F");
            pitchField = env->GetFieldID(entityClass, "field_70125_A", "F");

            jstring worldstring = env->NewStringUTF("net.minecraft.world.World");
            jclass worldclass = (jclass)env->CallObjectMethod(classLoader, loadClass, worldstring);
            playerListField = env->GetFieldID(worldclass, "field_73010_i", "Ljava/util/List;");
            ClearJniException(env);

            jclass listClass = env->FindClass("java/util/List");
            listSizeMethod = env->GetMethodID(listClass, "size", "()I");
            listGetMethod = env->GetMethodID(listClass, "get", "(I)Ljava/lang/Object;");

            jstring pcString = env->NewStringUTF("net.minecraft.client.multiplayer.PlayerControllerMP");
            jclass pcClass = (jclass)env->CallObjectMethod(classLoader, loadClass, pcString);
            attackMethod = env->GetMethodID(pcClass, "func_78764_a", "(Lnet/minecraft/entity/player/EntityPlayer;Lnet/minecraft/entity/Entity;)V");

            jstring elbString = env->NewStringUTF("net.minecraft.entity.EntityLivingBase");
            jclass elbClass = (jclass)env->CallObjectMethod(classLoader, loadClass, elbString);
            attackTimeField = env->GetFieldID(elbClass, "field_70724_aR", "I");
            hurtTimeField = env->GetFieldID(elbClass, "field_70737_aN", "I");
            deathTimeField = env->GetFieldID(elbClass, "field_70725_aQ", "I");
            moveForwardField = env->GetFieldID(elbClass, "field_70701_bs", "F");
            canBeSeenMethod = env->GetMethodID(elbClass, "func_70685_l", "(Lnet/minecraft/entity/Entity;)Z");
            env->DeleteLocalRef(elbString);
            env->DeleteLocalRef(elbClass);

            onGroundField = env->GetFieldID(entityClass, "field_70122_E", "Z");
            sprintingField = env->GetFieldID(entityClass, "field_70051_ag", "Z");
            if (env->ExceptionCheck()) env->ExceptionClear();

            rightClickMethod = env->GetMethodID(mcClass, "func_147121_ag", "()V");
            ClearJniException(env);

            objectMouseOverField = env->GetFieldID(mcClass, "field_71476_x", "Lnet/minecraft/util/MovingObjectPosition;");
            if (ClearJniException(env)) {
                objectMouseOverField = nullptr;
            }

            isAirBlockMethod = env->GetMethodID(worldclass, "func_175623_d", "(Lnet/minecraft/util/BlockPos;)Z");
            if (ClearJniException(env)) {
                isAirBlockMethod = nullptr;
            }

            jfieldID gameSettingsField = env->GetFieldID(mcClass, "field_71474_y", "Lnet/minecraft/client/settings/GameSettings;");
            if (ClearJniException(env)) {
                gameSettingsField = nullptr;
            }

            jclass gameSettingsClass = LoadMinecraftClass(env, classLoader, loadClass, "net.minecraft.client.settings.GameSettings");
            jclass keyBindingClassLocal = LoadMinecraftClass(env, classLoader, loadClass, "net.minecraft.client.settings.KeyBinding");
            jclass blockPosClassLocal = LoadMinecraftClass(env, classLoader, loadClass, "net.minecraft.util.BlockPos");
            jclass movingObjectClass = LoadMinecraftClass(env, classLoader, loadClass, "net.minecraft.util.MovingObjectPosition");
            jclass enumClass = LoadMinecraftClass(env, classLoader, loadClass, "java.lang.Enum");
            jclass entityPlayerClass = LoadMinecraftClass(env, classLoader, loadClass, "net.minecraft.entity.player.EntityPlayer");
            jclass itemStackClass = LoadMinecraftClass(env, classLoader, loadClass, "net.minecraft.item.ItemStack");
            jclass itemBlockClassLocal = LoadMinecraftClass(env, classLoader, loadClass, "net.minecraft.item.ItemBlock");
            jclass keyboardClassLocal = LoadMinecraftClass(env, classLoader, loadClass, "org.lwjgl.input.Keyboard");

            jfieldID keyBindSneakField = nullptr;
            jfieldID keyCodeField = nullptr;
            if (gameSettingsClass != nullptr) {
                keyBindSneakField = env->GetFieldID(gameSettingsClass, "field_74311_E", "Lnet/minecraft/client/settings/KeyBinding;");
                if (ClearJniException(env)) {
                    keyBindSneakField = nullptr;
                }
                keyBindAttackField = env->GetFieldID(gameSettingsClass, "field_74312_F", "Lnet/minecraft/client/settings/KeyBinding;");
                if (ClearJniException(env)) {
                    keyBindAttackField = nullptr;
                }
                keyBindUseItemField = env->GetFieldID(gameSettingsClass, "field_74313_G", "Lnet/minecraft/client/settings/KeyBinding;");
                if (ClearJniException(env)) {
                    keyBindUseItemField = nullptr;
                }
            }

            if (blockPosClassLocal != nullptr) {
                blockPosClass = (jclass)env->NewGlobalRef(blockPosClassLocal);
                blockPosCtor = env->GetMethodID(blockPosClassLocal, "<init>", "(III)V");
                if (ClearJniException(env)) blockPosCtor = nullptr;
                blockPosGetXMethod = env->GetMethodID(blockPosClassLocal, "func_177958_n", "()I");
                if (ClearJniException(env)) blockPosGetXMethod = nullptr;
                blockPosGetYMethod = env->GetMethodID(blockPosClassLocal, "func_177956_o", "()I");
                if (ClearJniException(env)) blockPosGetYMethod = nullptr;
                blockPosGetZMethod = env->GetMethodID(blockPosClassLocal, "func_177952_p", "()I");
                if (ClearJniException(env)) blockPosGetZMethod = nullptr;
            }

            if (movingObjectClass != nullptr) {
                movingObjectGetBlockPosMethod = env->GetMethodID(movingObjectClass, "func_178782_a", "()Lnet/minecraft/util/BlockPos;");
                if (ClearJniException(env)) movingObjectGetBlockPosMethod = nullptr;
                movingObjectSideHitField = env->GetFieldID(movingObjectClass, "field_178784_b", "Lnet/minecraft/util/EnumFacing;");
                if (ClearJniException(env)) movingObjectSideHitField = nullptr;

                typeOfHitField = env->GetFieldID(movingObjectClass, "field_72313_a", "Lnet/minecraft/util/MovingObjectPosition$MovingObjectType;");
                if (ClearJniException(env)) typeOfHitField = nullptr;

                entityHitField = env->GetFieldID(movingObjectClass, "field_72308_d", "Lnet/minecraft/entity/Entity;");
                if (ClearJniException(env)) entityHitField = nullptr;
            }

            leftClickCounterField = env->GetFieldID(mcClass, "field_71429_W", "I");
            if (ClearJniException(env)) leftClickCounterField = nullptr;

            clickMouseMethod = env->GetMethodID(mcClass, "func_147116_af", "()V");
            if (ClearJniException(env)) clickMouseMethod = nullptr;

            curBlockDamageMPField = env->GetFieldID(pcClass, "field_78770_f", "F");
            if (ClearJniException(env)) curBlockDamageMPField = nullptr;

            if (enumClass != nullptr) {
                enumOrdinalMethod = env->GetMethodID(enumClass, "ordinal", "()I");
                if (ClearJniException(env)) enumOrdinalMethod = nullptr;
            }

            if (entityPlayerClass != nullptr) {
                getHeldItemMethod = env->GetMethodID(entityPlayerClass, "func_71045_bC", "()Lnet/minecraft/item/ItemStack;");
                if (ClearJniException(env)) getHeldItemMethod = nullptr;
            }

            entityGetNameMethod = env->GetMethodID(entityClass, "func_70005_c_", "()Ljava/lang/String;");
            if (ClearJniException(env)) entityGetNameMethod = nullptr;

            jclass netHandlerClass = LoadMinecraftClass(env, classLoader, loadClass, "net.minecraft.client.network.NetHandlerPlayClient");
            jclass collectionClass = env->FindClass("java/util/Collection");
            jclass networkPlayerInfoClass = LoadMinecraftClass(env, classLoader, loadClass, "net.minecraft.client.network.NetworkPlayerInfo");
            jclass gameProfileClass = env->FindClass("com/mojang/authlib/GameProfile");

            getNetHandlerMethod = env->GetMethodID(mcClass, "func_147114_u", "()Lnet/minecraft/client/network/NetHandlerPlayClient;");
            if (ClearJniException(env)) getNetHandlerMethod = nullptr;

            if (netHandlerClass != nullptr) {
                getPlayerInfoMapMethod = env->GetMethodID(netHandlerClass, "func_175106_d", "()Ljava/util/Collection;");
                if (ClearJniException(env)) getPlayerInfoMapMethod = nullptr;
            }

            if (collectionClass != nullptr) {
                collectionToArrayMethod = env->GetMethodID(collectionClass, "toArray", "()[Ljava/lang/Object;");
                if (ClearJniException(env)) collectionToArrayMethod = nullptr;
            }

            if (networkPlayerInfoClass != nullptr) {
                networkPlayerInfoGetProfileMethod = env->GetMethodID(networkPlayerInfoClass, "func_178845_a", "()Lcom/mojang/authlib/GameProfile;");
                if (ClearJniException(env)) networkPlayerInfoGetProfileMethod = nullptr;
            }

            if (gameProfileClass != nullptr) {
                gameProfileGetNameMethod = env->GetMethodID(gameProfileClass, "getName", "()Ljava/lang/String;");
                if (ClearJniException(env)) gameProfileGetNameMethod = nullptr;
            }

            if (netHandlerClass != nullptr) env->DeleteLocalRef(netHandlerClass);
            if (collectionClass != nullptr) env->DeleteLocalRef(collectionClass);
            if (networkPlayerInfoClass != nullptr) env->DeleteLocalRef(networkPlayerInfoClass);
            if (gameProfileClass != nullptr) env->DeleteLocalRef(gameProfileClass);

            if (itemStackClass != nullptr) {
                itemStackGetItemMethod = env->GetMethodID(itemStackClass, "func_77973_b", "()Lnet/minecraft/item/Item;");
                if (ClearJniException(env)) itemStackGetItemMethod = nullptr;
            }

            if (itemBlockClassLocal != nullptr) {
                itemBlockClass = (jclass)env->NewGlobalRef(itemBlockClassLocal);
            }

            if (keyboardClassLocal != nullptr) {
                keyboardClass = (jclass)env->NewGlobalRef(keyboardClassLocal);
                keyboardIsKeyDownMethod = env->GetStaticMethodID(keyboardClassLocal, "isKeyDown", "(I)Z");
                if (ClearJniException(env)) keyboardIsKeyDownMethod = nullptr;
            }

            if (keyBindingClassLocal != nullptr) {
                keyBindingClass = (jclass)env->NewGlobalRef(keyBindingClassLocal);
                setKeyBindStateMethod = env->GetStaticMethodID(keyBindingClassLocal, "func_74510_a", "(IZ)V");
                if (ClearJniException(env)) {
                    setKeyBindStateMethod = nullptr;
                }

                onPressedMethod = env->GetStaticMethodID(keyBindingClassLocal, "func_74507_a", "(I)V");
                if (ClearJniException(env)) {
                    onPressedMethod = nullptr;
                }

                keyCodeField = env->GetFieldID(keyBindingClassLocal, "field_74512_d", "I");
                if (ClearJniException(env)) {
                    keyCodeField = nullptr;
                }
            }

            jobject gameSettings = nullptr;
            jobject sneakKeybind = nullptr;
            if (g_mcObject != nullptr && gameSettingsField != nullptr && keyCodeField != nullptr) {
                gameSettings = env->GetObjectField(g_mcObject, gameSettingsField);
                if (!ClearJniException(env) && gameSettings != nullptr) {
                    if (keyBindSneakField != nullptr) {
                        sneakKeybind = env->GetObjectField(gameSettings, keyBindSneakField);
                        if (!ClearJniException(env) && sneakKeybind != nullptr) {
                            sneakKeyCode = env->GetIntField(sneakKeybind, keyCodeField);
                            ClearJniException(env);
                        }
                    }
                    if (keyBindAttackField != nullptr) {
                        jobject attackKeybind = env->GetObjectField(gameSettings, keyBindAttackField);
                        if (!ClearJniException(env) && attackKeybind != nullptr) {
                            attackKeyCode = env->GetIntField(attackKeybind, keyCodeField);
                            ClearJniException(env);
                            env->DeleteLocalRef(attackKeybind);
                        }
                    }
                    if (keyBindUseItemField != nullptr) {
                        jobject useItemKeybind = env->GetObjectField(gameSettings, keyBindUseItemField);
                        if (!ClearJniException(env) && useItemKeybind != nullptr) {
                            useItemKeyCode = env->GetIntField(useItemKeybind, keyCodeField);
                            ClearJniException(env);
                            env->DeleteLocalRef(useItemKeybind);
                        }
                    }
                }
            }

            if (gameSettingsClass != nullptr) env->DeleteLocalRef(gameSettingsClass);
            if (keyBindingClassLocal != nullptr) env->DeleteLocalRef(keyBindingClassLocal);
            if (blockPosClassLocal != nullptr) env->DeleteLocalRef(blockPosClassLocal);
            if (movingObjectClass != nullptr) env->DeleteLocalRef(movingObjectClass);
            if (enumClass != nullptr) env->DeleteLocalRef(enumClass);
            if (entityPlayerClass != nullptr) env->DeleteLocalRef(entityPlayerClass);
            if (itemStackClass != nullptr) env->DeleteLocalRef(itemStackClass);
            if (itemBlockClassLocal != nullptr) env->DeleteLocalRef(itemBlockClassLocal);
            if (keyboardClassLocal != nullptr) env->DeleteLocalRef(keyboardClassLocal);
            if (gameSettings != nullptr) env->DeleteLocalRef(gameSettings);
            if (sneakKeybind != nullptr) env->DeleteLocalRef(sneakKeybind);

            env->DeleteLocalRef(threadClass);
            env->DeleteLocalRef(currentThread);
            env->DeleteLocalRef(classLoader);
            env->DeleteLocalRef(classLoaderClass);
            env->DeleteLocalRef(mcClass);
            env->DeleteLocalRef(localMc);
            env->DeleteLocalRef(entityClass);
            env->DeleteLocalRef(worldclass);
            env->DeleteLocalRef(listClass);
            env->DeleteLocalRef(pcClass);

            g_hWnd = WindowFromDC(hDc);
            if (g_hWnd != nullptr) {
                Menu::Initialize(g_hWnd);

                oWndProc = (WNDPROC)SetWindowLongPtr(g_hWnd, GWLP_WNDPROC, (LONG_PTR)hkWndProc);

                glActiveTexture = (PFN_glActiveTexture)wglGetProcAddress("glActiveTexture");
                glUseProgram = (PFN_glUseProgram)wglGetProcAddress("glUseProgram");
                glBindBuffer = (PFN_glBindBuffer)wglGetProcAddress("glBindBuffer");
                glBindVertexArray = (PFN_glBindVertexArray)wglGetProcAddress("glBindVertexArray");

                OutputDebugStringA("[ImGui] Initialized!");
            }

            bFirstTime = false;
        }

        if (g_mcObject != nullptr && PlayerField != nullptr)
        {
            jobject currentPlayer = env->GetObjectField(g_mcObject, PlayerField);
            jobject currentWorld = env->GetObjectField(g_mcObject, WorldField);
            jobject playerController = env->GetObjectField(g_mcObject, playerControllerField);
            jobject playerList = nullptr;
            if (currentWorld != nullptr && playerListField != nullptr) {
                playerList = env->GetObjectField(currentWorld, playerListField);
            }

            if (currentPlayer != nullptr && playerList != nullptr && playerController != nullptr)
            {
                bool bCurMenuKeyState = (GetAsyncKeyState(VK_RSHIFT) & 0x8000) != 0;
                if (bCurMenuKeyState && !bLastMenuKeyState)
                {
                    Config::menuOpen = !Config::menuOpen;
                }
                bLastMenuKeyState = bCurMenuKeyState;

                if (Config::antiKbEnabled && currentPlayer != nullptr && hurtTimeField != nullptr && motionXField != nullptr && motionYField != nullptr && motionZField != nullptr)
                {
                    int currentHurtTime = env->GetIntField(currentPlayer, hurtTimeField);

                    if (currentHurtTime > 0 && lastPlayerHurtTime == 0)
                    {
                        bool humanError = RandomFloat(0.0f, 1.0f) < ClampFloat(Config::kbHumanErrorChance, 0.0f, 1.0f);

                        if (!humanError)
                        {
                            float horizontalFactor = ClampFloat(Config::kbReductionBase + RandomFloat(0.0f, Config::kbReductionVariance), 0.0f, 1.0f);
                            float verticalFactor = ClampFloat(Config::kbVerticalMultiplier, 0.0f, 1.0f);

                            double mX = env->GetDoubleField(currentPlayer, motionXField);
                            double mY = env->GetDoubleField(currentPlayer, motionYField);
                            double mZ = env->GetDoubleField(currentPlayer, motionZField);

                            env->SetDoubleField(currentPlayer, motionXField, mX * horizontalFactor);
                            env->SetDoubleField(currentPlayer, motionZField, mZ * horizontalFactor);
                            env->SetDoubleField(currentPlayer, motionYField, mY * verticalFactor);
                        }
                    }

                    lastPlayerHurtTime = currentHurtTime;
                }
                else
                {
                    lastPlayerHurtTime = 0;
                }

                std::vector<std::string> tabListNames;
                std::map<std::string, int> nameCount;
                if (Config::antiBotEnabled && entityGetNameMethod != nullptr && getNetHandlerMethod != nullptr && getPlayerInfoMapMethod != nullptr && collectionToArrayMethod != nullptr && networkPlayerInfoGetProfileMethod != nullptr && gameProfileGetNameMethod != nullptr)
                {
                    jobject netHandler = env->CallObjectMethod(g_mcObject, getNetHandlerMethod);
                    ClearJniException(env);
                    if (netHandler != nullptr) {
                        jobject playerInfoMap = env->CallObjectMethod(netHandler, getPlayerInfoMapMethod);
                        ClearJniException(env);
                        if (playerInfoMap != nullptr) {
                            jobjectArray infoArray = (jobjectArray)env->CallObjectMethod(playerInfoMap, collectionToArrayMethod);
                            ClearJniException(env);
                            if (infoArray != nullptr) {
                                jsize arrayLen = env->GetArrayLength(infoArray);
                                for (jsize j = 0; j < arrayLen; j++) {
                                    jobject info = env->GetObjectArrayElement(infoArray, j);
                                    if (info != nullptr) {
                                        jobject profile = env->CallObjectMethod(info, networkPlayerInfoGetProfileMethod);
                                        ClearJniException(env);
                                        if (profile != nullptr) {
                                            jstring nameStr = (jstring)env->CallObjectMethod(profile, gameProfileGetNameMethod);
                                            ClearJniException(env);
                                            if (nameStr != nullptr) {
                                                const char* nameC = env->GetStringUTFChars(nameStr, nullptr);
                                                if (nameC != nullptr) {
                                                    tabListNames.push_back(std::string(nameC));
                                                    nameCount[std::string(nameC)]++;
                                                    env->ReleaseStringUTFChars(nameStr, nameC);
                                                }
                                                env->DeleteLocalRef(nameStr);
                                            }
                                            env->DeleteLocalRef(profile);
                                        }
                                        env->DeleteLocalRef(info);
                                    }
                                }
                                env->DeleteLocalRef(infoArray);
                            }
                            env->DeleteLocalRef(playerInfoMap);
                        }
                        env->DeleteLocalRef(netHandler);
                    }
                }

                if (Config::killAuraEnabled)
                {
                    int playerCount = env->CallIntMethod(playerList, listSizeMethod);

                    double closestScore = 999.0;
                    jobject targetEntity = nullptr;

                    double myX = env->GetDoubleField(currentPlayer, posXField);
                    double myY = env->GetDoubleField(currentPlayer, posYField);
                    double myZ = env->GetDoubleField(currentPlayer, posZField);

                    float currentYaw = env->GetFloatField(currentPlayer, yawField);
                    float currentPitch = env->GetFloatField(currentPlayer, pitchField);

                    for (int i = 0; i < playerCount; i++)
                    {
                        jobject entity = env->CallObjectMethod(playerList, listGetMethod, i);

                        if (entity != nullptr && env->IsSameObject(entity, currentPlayer) == JNI_FALSE)
                        {
                            int hurtTime = 0;
                            if (hurtTimeField != nullptr) {
                                hurtTime = env->GetIntField(entity, hurtTimeField);
                            }

                            int deathTime = 0;
                            if (deathTimeField != nullptr) {
                                deathTime = env->GetIntField(entity, deathTimeField);
                            }

                            if (deathTime != 0) {
                                env->DeleteLocalRef(entity);
                                continue;
                            }

                            if (Config::antiBotEnabled && entityGetNameMethod != nullptr)
                            {
                                bool bot = false;

                                jstring entityName = (jstring)env->CallObjectMethod(entity, entityGetNameMethod);
                                ClearJniException(env);
                                if (entityName != nullptr) {
                                    const char* nameC = env->GetStringUTFChars(entityName, nullptr);
                                    if (nameC != nullptr) {
                                        std::string nameStr(nameC);
                                        env->ReleaseStringUTFChars(entityName, nameC);

                                        if (nameStr.empty())
                                            bot = true;

                                        if (!bot && nameCount[nameStr] > 1)
                                            bot = true;

                                        if (!bot) {
                                            bool inTab = false;
                                            for (const auto& tabName : tabListNames) {
                                                if (tabName == nameStr) { inTab = true; break; }
                                            }
                                            if (!inTab) bot = true;
                                        }
                                    }
                                    env->DeleteLocalRef(entityName);
                                } else {
                                    bot = true;
                                }

                                if (bot) {
                                    env->DeleteLocalRef(entity);
                                    continue;
                                }
                            }

                            bool canSee = true;
                            if (canBeSeenMethod != nullptr) {
                                canSee = env->CallBooleanMethod(currentPlayer, canBeSeenMethod, entity);
                                if (env->ExceptionCheck()) env->ExceptionClear();
                            }

                            if (!canSee) {
                                env->DeleteLocalRef(entity);
                                continue;
                            }

                            double eX = env->GetDoubleField(entity, posXField);
                            double eY = env->GetDoubleField(entity, posYField);
                            double eZ = env->GetDoubleField(entity, posZField);

                            double diffX = eX - myX;
                            double diffY = (eY + 1.0) - (myY + 1.62);
                            double diffZ = eZ - myZ;

                            double distance = sqrt(diffX * diffX + diffY * diffY + diffZ * diffZ);

                            float targetYaw = (float)(atan2(diffZ, diffX) * 180.0 / PI) - 90.0f;
                            float targetPitch = (float)(-(atan2(diffY, sqrt(diffX * diffX + diffZ * diffZ)) * 180.0 / PI));

                            float yawDiff = WrapAngle(targetYaw - currentYaw);
                            float angleDiff = sqrt(yawDiff * yawDiff + ((targetPitch - currentPitch) * (targetPitch - currentPitch)));

                            float dynamicReach = Config::baseReach + RandomFloat(0.0f, Config::reachVariance);
                            double targetScore = distance + (static_cast<double>(hurtTime) * 0.02);

                            if (targetScore < closestScore && distance <= dynamicReach && angleDiff <= 90.0f)
                            {
                                closestScore = targetScore;
                                if (targetEntity != nullptr) env->DeleteLocalRef(targetEntity);
                                targetEntity = entity;
                            }
                            else
                            {
                                env->DeleteLocalRef(entity);
                            }
                        }
                        else if (entity != nullptr)
                        {
                            env->DeleteLocalRef(entity);
                        }
                    }

                    if (targetEntity != nullptr)
                    {
                        double targetX = env->GetDoubleField(targetEntity, posXField);
                        double targetY = env->GetDoubleField(targetEntity, posYField) + 1.0;
                        double targetZ = env->GetDoubleField(targetEntity, posZField);

                        double diffX = targetX - myX;
                        double myEyeY = myY + 1.62;
                        double diffY = targetY - myEyeY;
                        double diffZ = targetZ - myZ;

                        double dist = sqrt(diffX * diffX + diffZ * diffZ);

                        float targetYaw = (float)(atan2(diffZ, diffX) * 180.0 / PI) - 90.0f;
                        float targetPitch = (float)(-(atan2(diffY, dist) * 180.0 / PI));

                        float yawDiff = WrapAngle(targetYaw - currentYaw);
                        float pitchDiff = targetPitch - currentPitch;

                        float smoothFactor = ClampFloat(Config::rotationSpeed + RandomFloat(-0.08f, 0.08f), 0.05f, 1.0f);
                        float jitterAmount = 0.20f * (1.0f - smoothFactor);

                        float yawJitter = RandomFloat(-jitterAmount, jitterAmount);
                        float pitchJitter = RandomFloat(-jitterAmount, jitterAmount);

                        float smoothedYaw = currentYaw + (yawDiff * smoothFactor) + yawJitter;
                        float smoothedPitch = ClampFloat(currentPitch + (pitchDiff * smoothFactor) + pitchJitter, -90.0f, 90.0f);

                        env->SetFloatField(currentPlayer, yawField, smoothedYaw);
                        env->SetFloatField(currentPlayer, pitchField, smoothedPitch);

                        static ULONGLONG lastAttackTime = 0;
                        static ULONGLONG nextAttackDelay = 100;
                        static ULONGLONG lastCritJumpTime = 0;

                        ULONGLONG currentTime = GetTickCount64();
                        float postYawDiff = WrapAngle(targetYaw - smoothedYaw);
                        float postPitchDiff = targetPitch - smoothedPitch;
                        float attackAngle = ClampFloat(Config::attackAngle, 1.0f, 45.0f);
                        bool aimReady = std::fabs(postYawDiff) <= attackAngle && std::fabs(postPitchDiff) <= attackAngle;

                        if (currentTime - lastAttackTime >= nextAttackDelay && aimReady)
                        {
                            bool isOnGround = onGroundField != nullptr && env->GetBooleanField(currentPlayer, onGroundField);
                            double currentMotionY = motionYField != nullptr ? env->GetDoubleField(currentPlayer, motionYField) : 0.0;

                            if (Config::autoCritEnabled && isOnGround && currentMotionY <= 0.0 && currentTime - lastCritJumpTime >= 450 && dist <= 3.2)
                            {
                                env->SetDoubleField(currentPlayer, motionYField, 0.12);
                                lastCritJumpTime = currentTime;
                            }

                            bool isSprinting = false;
                            if (sprintingField != nullptr) {
                                isSprinting = env->GetBooleanField(currentPlayer, sprintingField);
                            }

                            if (Config::wTapEnabled && isSprinting && sprintingField != nullptr) {
                                env->SetBooleanField(currentPlayer, sprintingField, false);
                            }

                            bool shouldBlockHit = Config::blockHitEnabled &&
                                                  rightClickMethod != nullptr &&
                                                  dist <= 3.5 &&
                                                  ((static_cast<double>(rand()) / RAND_MAX) <= Config::blockHitChance);

                            if (shouldBlockHit) {
                                env->CallVoidMethod(g_mcObject, rightClickMethod);
                                if (env->ExceptionCheck()) env->ExceptionClear();
                            }

                            if (swingMethod != nullptr) {
                                env->CallVoidMethod(currentPlayer, swingMethod);
                            }

                            if (attackMethod != nullptr) {
                                env->CallVoidMethod(playerController, attackMethod, currentPlayer, targetEntity);
                            }

                            if (Config::wTapEnabled && isSprinting && sprintingField != nullptr) {
                                env->SetBooleanField(currentPlayer, sprintingField, true);
                            }

                            lastAttackTime = currentTime;
                            nextAttackDelay = GetRandomAttackDelay();

                            if (env->ExceptionCheck()) {
                                env->ExceptionClear();
                            }
                        }

                env->DeleteLocalRef(targetEntity);
                    }
                }

                static bool safeWalkPressedSneak = false;
                static ULONGLONG lastSafeWalkClickTime = 0;

                bool canSetSneak = keyBindingClass != nullptr && setKeyBindStateMethod != nullptr && sneakKeyCode != 0;
                auto setSneak = [&](bool pressed)
                {
                    if (canSetSneak) {
                        env->CallStaticVoidMethod(keyBindingClass, setKeyBindStateMethod, sneakKeyCode, pressed ? JNI_TRUE : JNI_FALSE);
                        if (env->ExceptionCheck()) env->ExceptionClear();
                        safeWalkPressedSneak = pressed;
                    }
                };

                if (Config::safeWalkEnabled && canSetSneak && blockPosClass != nullptr && blockPosCtor != nullptr && isAirBlockMethod != nullptr && posXField != nullptr && posYField != nullptr && posZField != nullptr && onGroundField != nullptr)
                {
                    bool userSneaking = false;
                    if (keyboardClass != nullptr && keyboardIsKeyDownMethod != nullptr) {
                        userSneaking = env->CallStaticBooleanMethod(keyboardClass, keyboardIsKeyDownMethod, sneakKeyCode) == JNI_TRUE;
                        if (env->ExceptionCheck()) env->ExceptionClear();
                    }

                    double myX = env->GetDoubleField(currentPlayer, posXField);
                    double myY = env->GetDoubleField(currentPlayer, posYField);
                    double myZ = env->GetDoubleField(currentPlayer, posZField);
                    bool isOnGround = env->GetBooleanField(currentPlayer, onGroundField) == JNI_TRUE;

                    int blockX = static_cast<int>(floor(myX));
                    int blockY = static_cast<int>(floor(myY - 1.0));
                    int blockZ = static_cast<int>(floor(myZ));

                    jobject currentBlock = env->NewObject(blockPosClass, blockPosCtor, blockX, blockY, blockZ);
                    bool overAir = false;
                    if (currentBlock != nullptr) {
                        overAir = env->CallBooleanMethod(currentWorld, isAirBlockMethod, currentBlock) == JNI_TRUE;
                        if (env->ExceptionCheck()) env->ExceptionClear();
                    }

                    auto heldItemIsBlock = [&]() -> bool
                    {
                        if (getHeldItemMethod == nullptr || itemStackGetItemMethod == nullptr || itemBlockClass == nullptr) {
                            return false;
                        }

                        jobject heldStack = env->CallObjectMethod(currentPlayer, getHeldItemMethod);
                        if (env->ExceptionCheck() || heldStack == nullptr) {
                            ClearJniException(env);
                            return false;
                        }

                        jobject item = env->CallObjectMethod(heldStack, itemStackGetItemMethod);
                        bool result = false;
                        if (!env->ExceptionCheck() && item != nullptr) {
                            result = env->IsInstanceOf(item, itemBlockClass) == JNI_TRUE;
                        } else {
                            ClearJniException(env);
                        }

                        if (item != nullptr) env->DeleteLocalRef(item);
                        env->DeleteLocalRef(heldStack);
                        return result;
                    };

                    auto lookingAtEdgeSide = [&]() -> bool
                    {
                        if (currentBlock == nullptr || objectMouseOverField == nullptr || movingObjectGetBlockPosMethod == nullptr || movingObjectSideHitField == nullptr || enumOrdinalMethod == nullptr || blockPosGetXMethod == nullptr || blockPosGetYMethod == nullptr || blockPosGetZMethod == nullptr) {
                            return false;
                        }

                        jobject hit = env->GetObjectField(g_mcObject, objectMouseOverField);
                        if (env->ExceptionCheck() || hit == nullptr) {
                            ClearJniException(env);
                            return false;
                        }

                        jobject hitBlock = env->CallObjectMethod(hit, movingObjectGetBlockPosMethod);
                        jobject side = env->GetObjectField(hit, movingObjectSideHitField);
                        bool result = false;

                        if (!env->ExceptionCheck() && hitBlock != nullptr && side != nullptr) {
                            int facing = env->CallIntMethod(side, enumOrdinalMethod);
                            if (!env->ExceptionCheck() && facing >= 2 && facing <= 5) {
                                int expectedX = blockX;
                                int expectedY = blockY;
                                int expectedZ = blockZ;

                                if (facing == 2) expectedZ += 1;
                                else if (facing == 3) expectedZ -= 1;
                                else if (facing == 4) expectedX += 1;
                                else if (facing == 5) expectedX -= 1;

                                int hitX = env->CallIntMethod(hitBlock, blockPosGetXMethod);
                                int hitY = env->CallIntMethod(hitBlock, blockPosGetYMethod);
                                int hitZ = env->CallIntMethod(hitBlock, blockPosGetZMethod);
                                if (!env->ExceptionCheck()) {
                                    result = hitX == expectedX && hitY == expectedY && hitZ == expectedZ;
                                }
                            }
                        }

                        ClearJniException(env);
                        if (side != nullptr) env->DeleteLocalRef(side);
                        if (hitBlock != nullptr) env->DeleteLocalRef(hitBlock);
                        env->DeleteLocalRef(hit);
                        return result;
                    };

                    auto tryPlaceLookedBlock = [&]()
                    {
                        ULONGLONG currentTime = GetTickCount64();
                        ULONGLONG delay = static_cast<ULONGLONG>(ClampFloat(Config::safeWalkClickDelay, 50.0f, 1000.0f));
                        if (currentTime - lastSafeWalkClickTime >= delay && lookingAtEdgeSide() && heldItemIsBlock()) {
                            lastSafeWalkClickTime = currentTime;
                            env->CallVoidMethod(g_mcObject, rightClickMethod);
                            if (env->ExceptionCheck()) env->ExceptionClear();
                        }
                    };

                    if (userSneaking) {
                        safeWalkPressedSneak = false;
                    } else if (!isOnGround) {
                        setSneak(false);
                    } else if (Config::safeWalkMode == 0) {
                        setSneak(overAir);
                        if (overAir && Config::safeWalkAutoClick && rightClickMethod != nullptr) {
                            tryPlaceLookedBlock();
                        }
                    } else {
                        setSneak(false);
                        if (overAir) {
                            if (motionXField != nullptr && motionZField != nullptr) {
                                double motionX = env->GetDoubleField(currentPlayer, motionXField);
                                double motionZ = env->GetDoubleField(currentPlayer, motionZField);
                                double slowdown = static_cast<double>(ClampFloat(Config::breezilySlowdown, 0.2f, 1.0f));
                                env->SetDoubleField(currentPlayer, motionXField, motionX * slowdown);
                                env->SetDoubleField(currentPlayer, motionZField, motionZ * slowdown);
                            }

                            if (Config::safeWalkAutoClick && rightClickMethod != nullptr && lookingAtEdgeSide() && heldItemIsBlock()) {
                                tryPlaceLookedBlock();
                            } else {
                                setSneak(true);
                            }
                        }
                    }

                    if (currentBlock != nullptr) env->DeleteLocalRef(currentBlock);
                }
                else if (safeWalkPressedSneak)
                {
                    setSneak(false);
                }

                if (swingMethod == nullptr && currentPlayer != nullptr) {
                    jclass playerClass = env->GetObjectClass(currentPlayer);
                    if (playerClass != nullptr) {
                        swingMethod = env->GetMethodID(playerClass, "func_71038_i", "()V");
                        env->DeleteLocalRef(playerClass);
                    }
                }
                if (Config::autoClickerEnabled && swingMethod != nullptr && leftClickCounterField != nullptr)
                {
                    static ULONGLONG ac_nextLeftTime = 0;
                    static ULONGLONG ac_nextRightTime = 0;
                    static int ac_leftTicksDown = 0;
                    static int ac_rightTicksDown = 0;

                    bool lmbDown = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
                    bool rmbDown = (GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0;
                    ULONGLONG currentTime = GetTickCount64();

                    if (Config::acLeftClick)
                    {
                        env->SetIntField(g_mcObject, leftClickCounterField, 0);
                        ClearJniException(env);

                        if (currentTime >= ac_nextLeftTime)
                        {
                            if (!lmbDown) {
                                ac_leftTicksDown = 0;
                            } else {
                                ac_leftTicksDown++;
                            }

                            if (lmbDown && ac_leftTicksDown > 1)
                            {
                                double clicks = Config::acMinCps + (static_cast<double>(rand()) / RAND_MAX) * (Config::acMaxCps - Config::acMinCps);
                                long nextDelayMs = static_cast<long>(1000.0 / clicks);

                                if (nextDelayMs >= 100 && Config::acButterfly) {
                                    nextDelayMs = static_cast<long>((static_cast<double>(rand()) / RAND_MAX) * 100.0);
                                }

                                ac_nextLeftTime = currentTime + nextDelayMs;

                                int hitType = -1;
                                jobject hitEntity = nullptr;

                                if (objectMouseOverField != nullptr && typeOfHitField != nullptr && enumOrdinalMethod != nullptr)
                                {
                                    jobject mouseOver = env->GetObjectField(g_mcObject, objectMouseOverField);
                                    if (mouseOver != nullptr)
                                    {
                                        jobject typeOfHit = env->GetObjectField(mouseOver, typeOfHitField);
                                        if (typeOfHit != nullptr)
                                        {
                                            hitType = env->CallIntMethod(typeOfHit, enumOrdinalMethod);
                                            ClearJniException(env);
                                            env->DeleteLocalRef(typeOfHit);
                                        }

                                        if (hitType == 2 && entityHitField != nullptr) {
                                            hitEntity = env->GetObjectField(mouseOver, entityHitField);
                                        }

                                        env->DeleteLocalRef(mouseOver);
                                    }
                                }

                                bool doClick = true;

                                if (hitType == 1 && Config::acBreakBlocks) {
                                    doClick = false;
                                }

                                if (doClick)
                                {
                                    if (hitType == 1 && !Config::acBreakBlocks && curBlockDamageMPField != nullptr && playerController != nullptr) {
                                        env->SetFloatField(playerController, curBlockDamageMPField, 0.0f);
                                        ClearJniException(env);
                                    }

                                    if (keyBindingClass != nullptr && setKeyBindStateMethod != nullptr && onPressedMethod != nullptr && attackKeyCode != 0)
                                    {
                                        env->CallStaticVoidMethod(keyBindingClass, setKeyBindStateMethod, attackKeyCode, JNI_TRUE);
                                        ClearJniException(env);
                                        env->CallStaticVoidMethod(keyBindingClass, onPressedMethod, attackKeyCode);
                                        ClearJniException(env);
                                    }

                                    if (hitEntity != nullptr) {
                                        env->DeleteLocalRef(hitEntity);
                                        hitEntity = nullptr;
                                    }

                                    if (Config::acJitter && yawField != nullptr && pitchField != nullptr)
                                    {
                                        float jitterAmount = 0.5f;
                                        float jitterYaw = (static_cast<float>(((static_cast<double>(rand()) / RAND_MAX) * 2.0) - 1.0)) * jitterAmount;
                                        float jitterPitch = (static_cast<float>(((static_cast<double>(rand()) / RAND_MAX) * 2.0) - 1.0)) * jitterAmount;

                                        float curYaw = env->GetFloatField(currentPlayer, yawField);
                                        float curPitch = env->GetFloatField(currentPlayer, pitchField);

                                        env->SetFloatField(currentPlayer, yawField, curYaw + jitterYaw);
                                        env->SetFloatField(currentPlayer, pitchField, curPitch + jitterPitch);
                                        ClearJniException(env);
                                    }
                                }
                            }
                        }
                    }

                    if (Config::acRightClick && rightClickMethod != nullptr)
                    {
                        if (currentTime >= ac_nextRightTime)
                        {
                            if (!rmbDown) {
                                ac_rightTicksDown = 0;
                            } else {
                                ac_rightTicksDown++;
                            }

                            if (rmbDown && ac_rightTicksDown > 1)
                            {
                                double clicks = Config::acMinCps + (static_cast<double>(rand()) / RAND_MAX) * (Config::acMaxCps - Config::acMinCps);
                                long nextDelayMs = static_cast<long>(1000.0 / clicks);

                                if (nextDelayMs >= 100 && Config::acButterfly) {
                                    nextDelayMs = static_cast<long>((static_cast<double>(rand()) / RAND_MAX) * 100.0);
                                }

                                ac_nextRightTime = currentTime + nextDelayMs;

                                if (keyBindingClass != nullptr && setKeyBindStateMethod != nullptr && onPressedMethod != nullptr && useItemKeyCode != 0)
                                {
                                    env->CallStaticVoidMethod(keyBindingClass, setKeyBindStateMethod, useItemKeyCode, JNI_TRUE);
                                    ClearJniException(env);
                                    env->CallStaticVoidMethod(keyBindingClass, onPressedMethod, useItemKeyCode);
                                    ClearJniException(env);
                                }
                            }
                        }
                    }
                }

                env->DeleteLocalRef(currentPlayer);
                env->DeleteLocalRef(currentWorld);
                env->DeleteLocalRef(playerController);
                env->DeleteLocalRef(playerList);
            }
        }
    }

    GLint lastTexture, lastBlendSrc, lastBlendDst;
    GLint lastViewport[4], lastScissorBox[4];
    GLboolean lastEnableBlend, lastEnableDepthTest, lastEnableScissorTest, lastEnableCullFace;

    glGetIntegerv(GL_TEXTURE_BINDING_2D, &lastTexture);
    glGetIntegerv(GL_BLEND_SRC, &lastBlendSrc);
    glGetIntegerv(GL_BLEND_DST, &lastBlendDst);
    glGetIntegerv(GL_VIEWPORT, lastViewport);
    glGetIntegerv(GL_SCISSOR_BOX, lastScissorBox);

    lastEnableBlend = glIsEnabled(GL_BLEND);
    lastEnableDepthTest = glIsEnabled(GL_DEPTH_TEST);
    lastEnableScissorTest = glIsEnabled(GL_SCISSOR_TEST);
    lastEnableCullFace = glIsEnabled(GL_CULL_FACE);

    ImGui_ImplOpenGL2_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();

    Menu::Render();

    ImGui::Render();
    ImGui_ImplOpenGL2_RenderDrawData(ImGui::GetDrawData());

    glBindTexture(GL_TEXTURE_2D, lastTexture);
    glBlendFunc(lastBlendSrc, lastBlendDst);

    if (lastEnableBlend) glEnable(GL_BLEND); else glDisable(GL_BLEND);
    if (lastEnableDepthTest) glEnable(GL_DEPTH_TEST); else glDisable(GL_DEPTH_TEST);
    if (lastEnableScissorTest) glEnable(GL_SCISSOR_TEST); else glDisable(GL_SCISSOR_TEST);
    if (lastEnableCullFace) glEnable(GL_CULL_FACE); else glDisable(GL_CULL_FACE);

    glViewport(lastViewport[0], lastViewport[1], lastViewport[2], lastViewport[3]);
    glScissor(lastScissorBox[0], lastScissorBox[1], lastScissorBox[2], lastScissorBox[3]);

    BOOL result = oSwapBuffers(hDc);

    return result;
}
