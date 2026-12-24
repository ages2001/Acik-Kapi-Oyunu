## 4. OpenGL ES 2 through ANGLE for UWP on NT 3.1 (23 Dec) - SEEN
* `GLAPP.APPX` (own, src/test/uwp/glapp.cpp) with Microsoft's own libEGL.dll / libGLESv2.dll from NuGet ANGLE.WindowsStore 2.1.13 (the way cocos2d-x games such as Hill Climb Racing draw in a UWP program): 40 turning see-through sprites, 3.1 pictures/s at 640 x 461 in the emulated machine; picture 05 (16-colour VGA).
* ANGLE compiles its shaders with Microsoft's D3DCompiler_47.dll at run time. That DLL runs on NT 3.1 (placed as D3DCMP47.DLL). It is NOT in REX's packages: source for them still to be settled.
* Repaired on the way: a runtime copy placed beside a program under a short name was ignored when its DLL is on the list "only later systems have it" (rexldr.c).

