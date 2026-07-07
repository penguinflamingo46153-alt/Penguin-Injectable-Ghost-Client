# Minecraft C++ Injectable Ghost Client (JNI Hooking Architecture)

**Disclaimer:** This project is created strictly for **educational purposes** to demonstrate C++ to JVM interoperability, memory hooking, and OpenGL rendering overlays. It is not intended to be used maliciously on public servers. I am releasing this because there are very few open-source examples explaining how to properly hook and interact with the JVM from C++.

---

## 🏗️ Technical Breakdown & Architecture

This document explains how a C++ DLL can interface with a running Java Virtual Machine (JVM) to read, modify, and extend a Java application's runtime behavior — using the well-known game Minecraft 1.8.8/1.8.9 as a concrete example. No specific "cheat" features are described; instead, the focus is entirely on the infrastructure.

### Prerequisites & Tooling
1. **A C++ compiler** targeting x64/x86 Windows (MSVC) producing a DLL.
2. **A method to inject the DLL** into the target Java process.
3. **The Java Native Interface (JNI) headers** (`jni.h`, `jni_md.h`) from a JDK matching the target JVM version (source code has jdk1.8.0_481 download : https://www.oracle.com/java/technologies/javase/javase8u211-later-archive-downloads.html this for 1.8.9 minecraft)

4. **MinHook** to intercept Win32/OpenGL functions at runtime.
5. **Dear ImGui** (OpenGL2 + Win32 backend) for drawing overlay windows.
6. **MCP (Mod Coder Pack) mappings** to translate obfuscated game functions/fields to human-readable names.

### Core Architecture: Two Worlds
The fundamental challenge: your code runs in a C++ DLL, but the game runs on a Java VM. These are separate runtimes with separate memory spaces.

#### Step 1: Acquiring the JVM
When Java starts, it loads `jvm.dll`. Your injected DLL finds this with `GetModuleHandleA("jvm.dll")`. From there, `JNI_GetCreatedJavaVMs` returns a pointer to the running `JavaVM` object (`g_jvm`).

#### Step 2: Attaching Your Thread to the JVM
C++ threads are NOT automatically known to the JVM. You must call `g_jvm->AttachCurrentThread()` to register your thread with the JVM, which gives you a `JNIEnv*` pointer.
*Critical rule:* Attach once, reuse, detach only at shutdown to avoid memory leaks.

#### Step 3: Finding Game Objects in the JVM
Using the context class loader:
```cpp
jmethodID getContextClassLoader = env->GetMethodID(threadClass, "getContextClassLoader", "()Ljava/lang/ClassLoader;");
jobject classLoader = env->CallObjectMethod(currentThread, getContextClassLoader);


From here, use loadClass to get classes, then GetStaticFieldID / GetFieldID / GetMethodID to interact with the game instance using MCP mapped names.

Step 4: Execution Inside the Game Loop
State changes only during the game's main loop. The cleanest approach is hooking wglSwapBuffers from opengl32.dll using MinHook. Inside your hook, you have a frame-accurate execution point that fires 60+ times per second to do JNI reads/writes and render the ImGui overlay.

Design Patterns & Gotchas
Singleton Caching: Cache jfieldID, jmethodID once in a if (bFirstTime) block. Never look them up per-frame.
Global References: Use env->NewGlobalRef(localRef) to keep Java objects alive across frames (essential for the Minecraft singleton).
Error Handling: Always use env->ExceptionCheck() and env->ExceptionClear() after JNI calls to prevent JVM crashes.
Clean Unload: Disable MinHook -> Restore WndProc -> Shutdown ImGui -> Detach JVM Thread -> FreeLibraryAndExitThread.
🛠️ How to Build
Open the .vcxproj file in Visual Studio 2022.
Make sure you have the Java JDK installed on your system.
You may need to adjust the project's Include Directories to point to your JDK's include and include/win32 folders so that jni.h is found.
Build the project as Release (x64 or x86 depending on your target JVM architecture).
Inject the compiled .dll into the Minecraft process using any standard DLL injector.
