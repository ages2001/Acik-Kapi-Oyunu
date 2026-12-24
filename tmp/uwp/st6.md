## 6. XAML page with an OpenGL ES game in it, on NT 3.1 (23 Dec) - SEEN
* `XGLAPP.APPX` (own, src/test/uwp/xglapp.cpp): built the way cocos2d-x's Windows 10 template is (read in its sources, tag 3.14; Hill Climb Racing is a cocos2d-x game): SwapChainPanel on a Page in a Frame, ANGLE's swap chain when the page is loaded, a ThreadPool work item that draws without end, a second one with CoreIndependentInputSource for the pointer. A Button and a TextBlock lie on the picture. 40 sprites 5.5 pictures/s, 80 sprites 3.3 pictures/s at 640 x 461 in the emulated machine (several other machines ran at the same time). Button and pointer work. Picture 08.
* Shaders that only multiply (texture x colour, what cocos2d-x's sprites use) now go through the whole-number path of the rasteriser.

