/*
 * shimapi521.c - RetroExtender shim, batch 521: Direct2D's effects, worked out
 *                by the processor
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * An effect is a list of values and up to some pictures it takes in; its
 * output is a picture as well.  Nothing is worked out before it is drawn:
 * then each effect is asked for the pixels of a rectangle, and asks those
 * before it for what it needs.  A unit is a pixel; pixels are 8 bits a
 * colour, multiplied with alpha, as Direct2D's usual pictures are.
 *
 * Not there (CreateEffect says so): a program's own effects, LookupTable3D,
 * YCbCr, HighlightsShadows, Straighten, RgbToHue, HueToRgb, HdrToneMap,
 * WhiteLevelAdjustment.  Contrast, TemperatureTint, Vignette, Emboss,
 * EdgeDetection and Sharpen have no published formula: near, not the same.
 */
#include <windows.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include "rex.h"
#include "shimhost.h"
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
typedef struct { int l, t, r, b; } IR;
typedef struct { GUID id; const char *name; int lo, hi; const char *p; } FXD;
typedef struct { char type, name[31]; BYTE *d; DWORD n; } PR;
typedef struct EF { void *const *v; LONG ref; struct { void *const *v; struct EF *e; } out; void *fac; int id, np, ni; PR p[18]; void **in; } EF;
int rexsh_d2_src(void *img, IR *bounds, const IR *need, DWORD *out);          /* shimapi428.c: a bitmap, a command list */
int rexsh_d2_wic(void *src, int *w, int *h, DWORD **px);
#define INF 4000000
#define VT(p, n) (((void **)*(void **)(p))[n])
static void *mem(DWORD n) { return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n ? n : 1); }
static void fre(void *p) { if (p) HeapFree(GetProcessHeap(), 0, p); }
static void addr(void *p) { if (p) ((ULONG (WINAPI *)(void *))VT(p, 1))(p); }
static void rele(void *p) { if (p) ((ULONG (WINAPI *)(void *))VT(p, 2))(p); }
enum { F_GAUSSIANBLUR, F_DIRECTIONALBLUR, F_SHADOW, F_COLORMATRIX, F_FLOOD, F_CROP, F_COMPOSITE, F_BLEND, F_BORDER, F_SCALE, F_2DAFFINETRANSFORM, F_3DTRANSFORM, F_3DPERSPECTIVETRANSFORM, F_ARITHMETICCOMPOSITE, F_ALPHAMASK, F_CROSSFADE, F_OPACITY, F_TINT, F_SATURATION, F_HUEROTATION, F_BRIGHTNESS, F_CONTRAST, F_EXPOSURE, F_GRAYSCALE, F_INVERT, F_SEPIA, F_POSTERIZE, F_TEMPERATURETINT, F_VIGNETTE, F_CHROMAKEY, F_GAMMATRANSFER, F_LINEARTRANSFER, F_TABLETRANSFER, F_DISCRETETRANSFER, F_LUMINANCETOALPHA, F_PREMULTIPLY, F_UNPREMULTIPLY, F_OPACITYMETADATA, F_DPICOMPENSATION, F_COLORMANAGEMENT, F_HISTOGRAM, F_BITMAPSOURCE, F_TILE, F_ATLAS, F_TURBULENCE, F_MORPHOLOGY, F_DISPLACEMENTMAP, F_CONVOLVEMATRIX, F_EMBOSS, F_EDGEDETECTION, F_SHARPEN, F_DISTANTDIFFUSE, F_DISTANTSPECULAR, F_POINTDIFFUSE, F_POINTSPECULAR, F_SPOTDIFFUSE, F_SPOTSPECULAR };
static const FXD FX[] = {
    { { 0x1FEB6D69, 0x2FE6, 0x4AC9, { 0x8C, 0x58, 0x1D, 0x7F, 0x93, 0xE7, 0xA6, 0xA5 } }, "GaussianBlur", 1, 1, "StandardDeviation f 3;Optimization e 1;BorderMode e 0" },
    { { 0x174319A6, 0x58E9, 0x49B2, { 0xBB, 0x63, 0xCA, 0xF2, 0xC8, 0x11, 0xA3, 0xDB } }, "DirectionalBlur", 1, 1, "StandardDeviation f 3;Angle f 0;Optimization e 1;BorderMode e 0" },
    { { 0xC67EA361, 0x1863, 0x4E69, { 0x89, 0xDB, 0x69, 0x5D, 0x3E, 0x9A, 0x5B, 0x6B } }, "Shadow", 1, 1, "BlurStandardDeviation f 3;Color 4 0 0 0 1;Optimization e 1" },
    { { 0x921F03D6, 0x641C, 0x47DF, { 0x85, 0x2D, 0xB4, 0xBB, 0x61, 0x53, 0xAE, 0x11 } }, "ColorMatrix", 1, 1, "ColorMatrix c 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0;AlphaMode e 1;ClampOutput b 0" },
    { { 0x61C23C20, 0xAE69, 0x4D8E, { 0x94, 0xCF, 0x50, 0x07, 0x8D, 0xF6, 0x38, 0xF2 } }, "Flood", 0, 0, "Color 4 0 0 0 1" },
    { { 0xE23F7110, 0x0E9A, 0x4324, { 0xAF, 0x47, 0x6A, 0x2C, 0x0C, 0x46, 0xF3, 0x5B } }, "Crop", 1, 1, "Rect 4 -4000000 -4000000 4000000 4000000;BorderMode e 0" },
    { { 0x48FC9F51, 0xF6AC, 0x48F1, { 0x8B, 0x58, 0x3B, 0x28, 0xAC, 0x46, 0xF7, 0x6D } }, "Composite", 1, 99, "Mode e 0" },
    { { 0x81C5B77B, 0x13F8, 0x4CDD, { 0xAD, 0x20, 0xC8, 0x90, 0x54, 0x7A, 0xC6, 0x5D } }, "Blend", 2, 2, "Mode e 0" },
    { { 0x2A2D49C0, 0x4ACF, 0x43C7, { 0x8C, 0x6A, 0x7C, 0x4A, 0x27, 0x87, 0x4D, 0x27 } }, "Border", 1, 1, "EdgeModeX e 0;EdgeModeY e 0" },
    { { 0x9DAF9369, 0x3846, 0x4D0E, { 0xA4, 0x4E, 0x0C, 0x60, 0x79, 0x34, 0xA5, 0xD7 } }, "Scale", 1, 1, "Scale 2 1 1;CenterPoint 2 0 0;InterpolationMode e 1;BorderMode e 0;Sharpness f 0" },
    { { 0x6AA97485, 0x6354, 0x4CFC, { 0x90, 0x8C, 0xE4, 0xA7, 0x4F, 0x62, 0xC9, 0x6C } }, "2DAffineTransform", 1, 1, "InterpolationMode e 1;BorderMode e 0;TransformMatrix m 1 0 0 1 0 0;Sharpness f 0" },
    { { 0xE8467B04, 0xEC61, 0x4B8A, { 0xB5, 0xDE, 0xD4, 0xD7, 0x3D, 0xEB, 0xEA, 0x5A } }, "3DTransform", 1, 1, "InterpolationMode e 1;BorderMode e 0;TransformMatrix x 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1" },
    { { 0xC2844D0B, 0x3D86, 0x46E7, { 0x85, 0xBA, 0x52, 0x6C, 0x92, 0x40, 0xF3, 0xFB } }, "3DPerspectiveTransform", 1, 1, "InterpolationMode e 1;BorderMode e 0;Depth f 1000;PerspectiveOrigin 2 0 0;LocalOffset 3 0 0 0;GlobalOffset 3 0 0 0;RotationOrigin 3 0 0 0;Rotation 3 0 0 0" },
    { { 0xFC151437, 0x049A, 0x4784, { 0xA2, 0x4A, 0xF1, 0xC4, 0xDA, 0xF2, 0x09, 0x87 } }, "ArithmeticComposite", 2, 2, "Coefficients 4 1 0 0 0;ClampOutput b 0" },
    { { 0xC80ECFF0, 0x3FD5, 0x4F05, { 0x83, 0x28, 0xC5, 0xD1, 0x72, 0x4B, 0x4F, 0x0A } }, "AlphaMask", 2, 2, "" },
    { { 0x12F575E8, 0x4DB1, 0x485F, { 0x9A, 0x84, 0x03, 0xA0, 0x7D, 0xD3, 0x82, 0x9F } }, "CrossFade", 2, 2, "Weight f 0.5" },
    { { 0x811D79A4, 0xDE28, 0x4454, { 0x80, 0x94, 0xC6, 0x46, 0x85, 0xF8, 0xBD, 0x4C } }, "Opacity", 1, 1, "Opacity f 1" },
    { { 0x36312B17, 0xF7DD, 0x4014, { 0x91, 0x5D, 0xFF, 0xCA, 0x76, 0x8C, 0xF2, 0x11 } }, "Tint", 1, 1, "Color 4 1 1 1 1;ClampOutput b 0" },
    { { 0x5CB2D9CF, 0x327D, 0x459F, { 0xA0, 0xCE, 0x40, 0xC0, 0xB2, 0x08, 0x6B, 0xF7 } }, "Saturation", 1, 1, "Saturation f 0.5" },
    { { 0x0F4458EC, 0x4B32, 0x491B, { 0x9E, 0x85, 0xBD, 0x73, 0xF4, 0x4D, 0x3E, 0xB6 } }, "HueRotation", 1, 1, "Angle f 0" },
    { { 0x8CEA8D1E, 0x77B0, 0x4986, { 0xB3, 0xB9, 0x2F, 0x0C, 0x0E, 0xAE, 0x78, 0x87 } }, "Brightness", 1, 1, "WhitePoint 2 1 1;BlackPoint 2 0 0" },
    { { 0xB648A78A, 0x0ED5, 0x4F80, { 0xA9, 0x4A, 0x8E, 0x82, 0x5A, 0xCA, 0x6B, 0x77 } }, "Contrast", 1, 1, "Contrast f 0;ClampInput b 0" },
    { { 0xB56C8CFA, 0xF634, 0x41EE, { 0xBE, 0xE0, 0xFF, 0xA6, 0x17, 0x10, 0x60, 0x04 } }, "Exposure", 1, 1, "ExposureValue f 0" },
    { { 0x36DDE0EB, 0x3725, 0x42E0, { 0x83, 0x6D, 0x52, 0xFB, 0x20, 0xAE, 0xE6, 0x44 } }, "Grayscale", 1, 1, "" },
    { { 0xE0C3784D, 0xCB39, 0x4E84, { 0xB6, 0xFD, 0x6B, 0x72, 0xF0, 0x81, 0x02, 0x63 } }, "Invert", 1, 1, "" },
    { { 0x3A1AF410, 0x5F1D, 0x4DBE, { 0x84, 0xDF, 0x91, 0x5D, 0xA7, 0x9B, 0x71, 0x53 } }, "Sepia", 1, 1, "Intensity f 0.5;AlphaMode e 1" },
    { { 0x2188945E, 0x33A3, 0x4366, { 0xB7, 0xBC, 0x08, 0x6B, 0xD0, 0x2D, 0x08, 0x84 } }, "Posterize", 1, 1, "RedValueCount u 4;GreenValueCount u 4;BlueValueCount u 4" },
    { { 0x89176087, 0x8AF9, 0x4A08, { 0xAE, 0xB1, 0x89, 0x5F, 0x38, 0xDB, 0x17, 0x66 } }, "TemperatureTint", 1, 1, "Temperature f 0;Tint f 0" },
    { { 0xC00C40BE, 0x5E67, 0x4CA3, { 0x95, 0xB4, 0xF4, 0xB0, 0x2C, 0x11, 0x51, 0x35 } }, "Vignette", 1, 1, "Color 4 0 0 0 1;TransitionSize f 0.1;Strength f 0.5" },
    { { 0x74C01F5B, 0x2A0D, 0x408C, { 0x88, 0xE2, 0xC7, 0xA3, 0xC7, 0x19, 0x77, 0x42 } }, "ChromaKey", 1, 1, "Color 3 0 0 0;Tolerance f 0.1;InvertAlpha b 0;Feather b 0" },
    { { 0x409444C4, 0xC419, 0x41A0, { 0xB0, 0xC1, 0x8C, 0xD0, 0xC0, 0xA1, 0x8E, 0x42 } }, "GammaTransfer", 1, 1, "RedAmplitude f 1;RedExponent f 1;RedOffset f 0;RedDisable b 0;GreenAmplitude f 1;GreenExponent f 1;GreenOffset f 0;GreenDisable b 0;BlueAmplitude f 1;BlueExponent f 1;BlueOffset f 0;BlueDisable b 0;AlphaAmplitude f 1;AlphaExponent f 1;AlphaOffset f 0;AlphaDisable b 0;ClampOutput b 0" },
    { { 0xAD47C8FD, 0x63EF, 0x4ACC, { 0x9B, 0x51, 0x67, 0x97, 0x9C, 0x03, 0x6C, 0x06 } }, "LinearTransfer", 1, 1, "RedYIntercept f 0;RedSlope f 1;RedDisable b 0;GreenYIntercept f 0;GreenSlope f 1;GreenDisable b 0;BlueYIntercept f 0;BlueSlope f 1;BlueDisable b 0;AlphaYIntercept f 0;AlphaSlope f 1;AlphaDisable b 0;ClampOutput b 0" },
    { { 0x5BF818C3, 0x5E43, 0x48CB, { 0xB6, 0x31, 0x86, 0x83, 0x96, 0xD6, 0xA1, 0xD4 } }, "TableTransfer", 1, 1, "RedTable B 0 1;RedDisable b 0;GreenTable B 0 1;GreenDisable b 0;BlueTable B 0 1;BlueDisable b 0;AlphaTable B 0 1;AlphaDisable b 0;ClampOutput b 0" },
    { { 0x90866FCD, 0x488E, 0x454B, { 0xAF, 0x06, 0xE5, 0x04, 0x1B, 0x66, 0xC3, 0x6C } }, "DiscreteTransfer", 1, 1, "RedTable B 0 1;RedDisable b 0;GreenTable B 0 1;GreenDisable b 0;BlueTable B 0 1;BlueDisable b 0;AlphaTable B 0 1;AlphaDisable b 0;ClampOutput b 0" },
    { { 0x41251AB7, 0x0BEB, 0x46F8, { 0x9D, 0xA7, 0x59, 0xE9, 0x3F, 0xCC, 0xE5, 0xDE } }, "LuminanceToAlpha", 1, 1, "" },
    { { 0x06EAB419, 0xDEED, 0x4018, { 0x80, 0xD2, 0x3E, 0x1D, 0x47, 0x1A, 0xDE, 0xB2 } }, "Premultiply", 1, 1, "" },
    { { 0xFB9AC489, 0xAD8D, 0x41ED, { 0x99, 0x99, 0xBB, 0x63, 0x47, 0xD1, 0x10, 0xF7 } }, "UnPremultiply", 1, 1, "" },
    { { 0x6C53006A, 0x4450, 0x4199, { 0xAA, 0x5B, 0xAD, 0x16, 0x56, 0xFE, 0xCE, 0x5E } }, "OpacityMetadata", 1, 1, "InputOpaqueRect 4 -4000000 -4000000 4000000 4000000" },
    { { 0x6C26C5C7, 0x34E0, 0x46FC, { 0x9C, 0xFD, 0xE5, 0x82, 0x37, 0x06, 0xE2, 0x28 } }, "DpiCompensation", 1, 1, "InterpolationMode e 1;BorderMode e 0;InputDpi f 96" },
    { { 0x1A28524C, 0xFDD6, 0x4AA4, { 0xAE, 0x8F, 0x83, 0x7E, 0xB8, 0x26, 0x7B, 0x37 } }, "ColorManagement", 1, 1, "SourceColorContext C;SourceRenderingIntent e 0;DestinationColorContext C;DestinationRenderingIntent e 0;AlphaMode e 1;Quality e 1" },
    { { 0x881DB7D0, 0xF7EE, 0x4D4D, { 0xA6, 0xD2, 0x46, 0x97, 0xAC, 0xC6, 0x6E, 0xE8 } }, "Histogram", 1, 1, "NumBins u 256;ChannelSelect e 0;HistogramOutput B" },
    { { 0x5FB6C24D, 0xC6DD, 0x4231, { 0x94, 0x04, 0x50, 0xF4, 0xD5, 0xC3, 0x25, 0x2D } }, "BitmapSource", 0, 0, "WicBitmapSource U;Scale 2 1 1;InterpolationMode e 1;EnableDPICorrection b 0;AlphaMode e 1;Orientation e 1" },
    { { 0xB0784138, 0x3B76, 0x4BC5, { 0xB1, 0x3B, 0x0F, 0xA2, 0xAD, 0x02, 0x65, 0x9F } }, "Tile", 1, 1, "Rect 4 0 0 100 100" },
    { { 0x913E2BE4, 0xFDCF, 0x4FE2, { 0xA5, 0xF0, 0x24, 0x54, 0xF1, 0x4F, 0xF4, 0x08 } }, "Atlas", 1, 1, "InputRect 4 -4000000 -4000000 4000000 4000000;InputPaddingRect 4 -4000000 -4000000 4000000 4000000" },
    { { 0xCF2BB6AE, 0x889A, 0x4AD7, { 0xBA, 0x29, 0xA2, 0xFD, 0x73, 0x2C, 0x9F, 0xC9 } }, "Turbulence", 0, 0, "Offset 2 0 0;Size 2 4000000 4000000;BaseFrequency 2 0.01 0.01;NumOctaves u 1;Seed i 0;Noise e 0;Stitchable b 0" },
    { { 0xEAE6C40D, 0x626A, 0x4C2D, { 0xBF, 0xCB, 0x39, 0x10, 0x01, 0xAB, 0xE2, 0x02 } }, "Morphology", 1, 1, "Mode e 0;Width u 1;Height u 1" },
    { { 0xEDC48364, 0x0417, 0x4111, { 0x94, 0x50, 0x43, 0x84, 0x5F, 0xA9, 0xF8, 0x90 } }, "DisplacementMap", 2, 2, "Scale f 0;XChannelSelect e 3;YChannelSelect e 3" },
    { { 0x407F8C08, 0x5533, 0x4331, { 0xA3, 0x41, 0x23, 0xCC, 0x38, 0x77, 0x84, 0x3E } }, "ConvolveMatrix", 1, 1, "KernelUnitLength 2 1 1;ScaleMode e 1;KernelSizeX u 3;KernelSizeY u 3;KernelMatrix B 0 0 0 0 1 0 0 0 0;Divisor f 1;Bias f 0;KernelOffset 2 0 0;PreserveAlpha b 0;BorderMode e 0;ClampOutput b 0" },
    { { 0xB1C5EB2B, 0x0348, 0x43F0, { 0x81, 0x07, 0x49, 0x57, 0xCA, 0xCB, 0xA2, 0xAE } }, "Emboss", 1, 1, "Height f 1;Direction f 0" },
    { { 0xEFF583CA, 0xCB07, 0x4AA9, { 0xAC, 0x5D, 0x2C, 0xC4, 0x4C, 0x76, 0x46, 0x0F } }, "EdgeDetection", 1, 1, "Strength f 0.5;BlurRadius f 0;Mode e 0;OverlayEdges b 0;AlphaMode e 1" },
    { { 0xC9B887CB, 0xC5FF, 0x4DC5, { 0x97, 0x79, 0x27, 0x3D, 0xCF, 0x41, 0x7C, 0x7D } }, "Sharpen", 1, 1, "Sharpness f 0;Threshold f 0" },
    { { 0x3E7EFD62, 0xA32D, 0x46D4, { 0xA8, 0x3C, 0x52, 0x78, 0x88, 0x9A, 0xC9, 0x54 } }, "DistantDiffuse", 1, 1, "Azimuth f 0;Elevation f 0;DiffuseConstant f 1;SurfaceScale f 1;Color 3 1 1 1;KernelUnitLength 2 1 1;ScaleMode e 1" },
    { { 0x428C1EE5, 0x77B8, 0x4450, { 0x8A, 0xB5, 0x72, 0x21, 0x9C, 0x21, 0xAB, 0xDA } }, "DistantSpecular", 1, 1, "Azimuth f 0;Elevation f 0;SpecularExponent f 1;SpecularConstant f 1;SurfaceScale f 1;Color 3 1 1 1;KernelUnitLength 2 1 1;ScaleMode e 1" },
    { { 0xB9E303C3, 0xC08C, 0x4F91, { 0x8B, 0x7B, 0x38, 0x65, 0x6B, 0xC4, 0x8C, 0x20 } }, "PointDiffuse", 1, 1, "LightPosition 3 0 0 0;DiffuseConstant f 1;SurfaceScale f 1;Color 3 1 1 1;KernelUnitLength 2 1 1;ScaleMode e 1" },
    { { 0x09C3CA26, 0x3AE2, 0x4F09, { 0x9E, 0xBC, 0xED, 0x38, 0x65, 0xD5, 0x3F, 0x22 } }, "PointSpecular", 1, 1, "LightPosition 3 0 0 0;SpecularExponent f 1;SpecularConstant f 1;SurfaceScale f 1;Color 3 1 1 1;KernelUnitLength 2 1 1;ScaleMode e 1" },
    { { 0x818A1105, 0x7932, 0x44F4, { 0xAA, 0x86, 0x08, 0xAE, 0x7B, 0x2F, 0x2C, 0x93 } }, "SpotDiffuse", 1, 1, "LightPosition 3 0 0 0;PointsAt 3 0 0 0;Focus f 1;LimitingConeAngle f 90;DiffuseConstant f 1;SurfaceScale f 1;Color 3 1 1 1;KernelUnitLength 2 1 1;ScaleMode e 1" },
    { { 0xEDAE421E, 0x7654, 0x4A37, { 0x9D, 0xB8, 0x71, 0xAC, 0xC1, 0xBE, 0xB3, 0xC1 } }, "SpotSpecular", 1, 1, "LightPosition 3 0 0 0;PointsAt 3 0 0 0;Focus f 1;LimitingConeAngle f 90;SpecularExponent f 1;SpecularConstant f 1;SurfaceScale f 1;Color 3 1 1 1;KernelUnitLength 2 1 1;ScaleMode e 1" } };

/* ---- rectangles, colours ---------------------------------------------------------------------------------------- */
static int none(const IR *a) { return a->r <= a->l || a->b <= a->t; }
static IR both(IR a, IR b) { if (b.l > a.l) a.l = b.l; if (b.t > a.t) a.t = b.t; if (b.r < a.r) a.r = b.r; if (b.b < a.b) a.b = b.b; if (none(&a)) a.l = a.t = a.r = a.b = 0; return a; }
static IR either(IR a, IR b) { if (none(&a)) return b; if (none(&b)) return a; if (b.l < a.l) a.l = b.l; if (b.t < a.t) a.t = b.t; if (b.r > a.r) a.r = b.r; if (b.b > a.b) a.b = b.b; return a; }
static int lim(double v) { return v < -INF ? -INF : v > INF ? INF : (int)v; }
static IR wide(IR a, int x, int y) { if (none(&a)) return a; a.l = lim((double)a.l - x); a.r = lim((double)a.r + x); a.t = lim((double)a.t - y); a.b = lim((double)a.b + y); return a; }
static IR ir(double l, double t, double r, double b) { IR a; a.l = lim(floor(l + 0.001)); a.t = lim(floor(t + 0.001)); a.r = lim(ceil(r - 0.001)); a.b = lim(ceil(b - 0.001)); return a; }
static const IR ALL = { -INF, -INF, INF, INF };
static int b8(double v) { return v <= 0 ? 0 : v >= 1 ? 255 : (int)(v * 255 + 0.5); }
static DWORD pk(int b, int g, int r, int a) { return (DWORD)a << 24 | (DWORD)r << 16 | (DWORD)g << 8 | (DWORD)b; }
static void un(DWORD p, float *c) { float a = (float)(p >> 24); if (a <= 0) { c[0] = c[1] = c[2] = c[3] = 0; return; } c[0] = (p >> 16 & 255) / a; c[1] = (p >> 8 & 255) / a; c[2] = (p & 255) / a; c[3] = a / 255; }          /* red green blue alpha, not multiplied */
static DWORD pm(const float *c) { float a = c[3] < 0 ? 0 : c[3] > 1 ? 1 : c[3], z[3]; int i; for (i = 0; i < 3; i++) z[i] = (c[i] < 0 ? 0 : c[i] > 1 ? 1 : c[i]) * a; return pk(b8(z[2]), b8(z[1]), b8(z[0]), b8(a)); }
static DWORD sc(DWORD c, int a) { a += a >> 7; return ((c & 0xFF00FF) * a >> 8 & 0xFF00FF) | ((c >> 8 & 0xFF00FF) * a & 0xFF00FF00UL); }
static DWORD plus(DWORD a, DWORD b) { DWORD o = 0; int i; for (i = 0; i < 32; i += 8) { DWORD v = (a >> i & 255) + (b >> i & 255); o |= (v > 255 ? 255 : v) << i; } return o; }
static DWORD mix(DWORD a, DWORD b, int t) { int u = 256 - t; return (((a & 0xFF00FF) * u + (b & 0xFF00FF) * t) >> 8 & 0xFF00FF) | (((a >> 8 & 0xFF00FF) * u + (b >> 8 & 0xFF00FF) * t) & 0xFF00FF00UL); }
/* d under s, the way of D2D1_COMPOSITE_MODE */
DWORD rexsh_d2_comp(DWORD d, DWORD s, int mode)
{
    int da = (int)(d >> 24), sa = (int)(s >> 24); switch (mode) {
    case 0: return sa == 255 ? s : sa ? plus(s, sc(d, 255 - sa)) : plus(s, d); case 1: return plus(d, sc(s, 255 - da)); case 2: return sc(s, da); case 3: return sc(d, sa); case 4: return sc(s, 255 - da); case 5: return sc(d, 255 - sa);
    case 6: return plus(sc(s, da), sc(d, 255 - sa)); case 7: return plus(sc(s, 255 - da), sc(d, sa)); case 8: return plus(sc(s, 255 - da), sc(d, 255 - sa)); case 9: return plus(s, d); case 10: case 11: return s;
    case 12: { int i; DWORD o = d & 0xFF000000UL; for (i = 0; i < 24; i += 8) { int c = d >> i & 255, k = s >> i & 255; o |= (DWORD)((da - c) * k / 255 + c * (255 - k) / 255) << i; } return o; }
    } return s;
}
/* what lies on a picture of w x h, by its place in the middle of pixels */
typedef struct { DWORD *px; IR at; } PIX;
static DWORD px(const PIX *p, int x, int y) { return x < p->at.l || y < p->at.t || x >= p->at.r || y >= p->at.b ? 0 : p->px[(DWORD)(y - p->at.t) * (p->at.r - p->at.l) + (x - p->at.l)]; }
static DWORD at(const PIX *p, double x, double y, int smooth)
{ int ix, iy, fx, fy; if (!smooth) return px(p, (int)floor(x), (int)floor(y)); x -= 0.5; y -= 0.5; ix = (int)floor(x); iy = (int)floor(y); fx = (int)((x - ix) * 256 + 0.5); fy = (int)((y - iy) * 256 + 0.5); if (!fx && !fy) return px(p, ix, iy); return mix(mix(px(p, ix, iy), px(p, ix + 1, iy), fx), mix(px(p, ix, iy + 1), px(p, ix + 1, iy + 1), fx), fy); }

/* ---- the values ------------------------------------------------------------------------------------------------------ */
static float F(const EF *e, int i, int k) { float f = 0; if (i < e->np && e->p[i].n >= (DWORD)(k + 1) * 4) memcpy(&f, e->p[i].d + k * 4, 4); return f; }
static int I(const EF *e, int i) { int f = 0; if (i < e->np && e->p[i].n >= 4) memcpy(&f, e->p[i].d, 4); return f; }
static int hr_type(char t) { switch (t) { case 'b': return 2; case 'u': return 3; case 'i': return 4; case 'f': return 5; case '2': return 6; case '3': return 7; case '4': return 8; case 'B': return 9; case 'U': return 10; case 'e': return 11; case 'm': return 14; case 'x': return 16; case 'c': return 17; case 'C': return 18; } return 0; }
static void values(EF *e, const char *s)
{
    while (*s && e->np < 18) {
        PR *p = &e->p[e->np++]; int k = 0; float f[20]; int n = 0; while (*s && *s != ' ') { if (k < 30) p->name[k++] = *s; s++; } while (*s == ' ') s++; p->type = *s ? *s++ : 0;
        while (*s && *s != ';') { char *q; if (*s == ' ') { s++; continue; } if (n < 20) f[n++] = (float)strtod(s, &q); s = q; } if (*s == ';') s++;
        p->d = (BYTE *)mem(80); if (!p->d) continue; if (p->type == 'U' || p->type == 'C') { p->n = 4; continue; } p->n = (DWORD)n * 4; if (strchr("beui", p->type)) { int v = (int)f[0]; memcpy(p->d, &v, 4); } else memcpy(p->d, f, n * 4);
    }
}

/* ---- asking for pictures --------------------------------------------------------------------------------------------- */
static void *const V_OUT[4]; static IR extent(EF *e, int deep); static int work(EF *e, const IR *n, DWORD *o, int deep);
static IR ext_of(void *img, int deep) { IR b; memset(&b, 0, sizeof b); if (!img || deep > 40) return b; if (*(void **)img == (void *)V_OUT) return extent(((struct { void *v; EF *e; } *)img)->e, deep + 1); if (!rexsh_d2_src(img, &b, NULL, NULL)) memset(&b, 0, sizeof b); return b; }
static int ask(void *img, const IR *n, DWORD *o, int deep) { if (!img || deep > 40 || none(n)) return 1; if (*(void **)img == (void *)V_OUT) return work(((struct { void *v; EF *e; } *)img)->e, n, o, deep + 1); return rexsh_d2_src(img, NULL, n, o); }
/* the pixels of n of input i; hard: the edge goes on for ever */
static int take(EF *e, int i, IR n, int hard, PIX *p, int deep)
{
    void *img = i < e->ni ? e->in[i] : NULL; IR b = ext_of(img, deep), m = both(n, b); int w = n.r - n.l, h = n.b - n.t, x, y; p->px = NULL; p->at = n; if (w <= 0 || h <= 0) return 1; if ((double)w * h > 64e6 || (p->px = (DWORD *)mem((DWORD)w * h * 4)) == NULL) return 0; if (none(&b)) return 1;
    if (none(&m)) { if (!hard) return 1; m.l = n.l >= b.r ? b.r - 1 : n.r <= b.l ? b.l : n.l > b.l ? n.l : b.l; m.r = m.l + 1; if (n.l < b.r && n.r > b.l) m.r = n.r < b.r ? n.r : b.r; m.t = n.t >= b.b ? b.b - 1 : n.b <= b.t ? b.t : n.t > b.t ? n.t : b.t; m.b = m.t + 1; if (n.t < b.b && n.b > b.t) m.b = n.b < b.b ? n.b : b.b; }
    if (!memcmp(&m, &n, sizeof m)) return ask(img, &n, p->px, deep);
    { PIX q; int ok; q.at = m; if ((q.px = (DWORD *)mem((DWORD)(m.r - m.l) * (m.b - m.t) * 4)) == NULL) return 0; ok = ask(img, &m, q.px, deep);
      for (y = 0; y < h; y++) for (x = 0; x < w; x++) { int X = n.l + x, Y = n.t + y; if (hard) { if (X < m.l) X = m.l; if (X >= m.r) X = m.r - 1; if (Y < m.t) Y = m.t; if (Y >= m.b) Y = m.b - 1; } p->px[(DWORD)y * w + x] = px(&q, X, Y); } fre(q.px); return ok; }
}

/* ---- blurring ----------------------------------------------------------------------------------------------------------- */
static int reach(float s) { int r = (int)ceil(s * 3); return r < 0 ? 0 : r > 750 ? 750 : r; }
static void line1(const DWORD *s, int st, DWORD *o, int n, const int *k, int r, int *acc)          /* n pixels st apart */
{
    int i, j, c; if (r <= 36) { for (i = 0; i < n; i++) { DWORD A = 0, B = 0, G = 0, R = 0, v; for (j = -r; j <= r; j++) { int p = i + j; DWORD q; if (p < 0 || p >= n) continue; q = s[p * st]; if (!q) continue; v = (DWORD)k[j < 0 ? -j : j]; B += (q & 255) * v; G += (q >> 8 & 255) * v; R += (q >> 16 & 255) * v; A += (q >> 24) * v; } o[i * st] = pk((int)(B + 32768 >> 16), (int)(G + 32768 >> 16), (int)(R + 32768 >> 16), (int)(A + 32768 >> 16)); } return; }
    { int d = (r * 2 / 3) / 2 * 2 + 1 > 1 ? r / 3 : 1, pass, *a = acc, *b = acc + n; double sig = r / 3.0; d = (int)((sqrt(4 * sig * sig + 1) - 1) / 2 + 0.5); if (d < 1) d = 1;          /* three boxes one after the other: a Gauss as near as the eye sees */
      for (c = 0; c < 32; c += 8) { for (i = 0; i < n; i++) a[i] = (int)(s[i * st] >> c & 255) << 12; for (pass = 0; pass < 3; pass++) { double sum = 0; for (i = -d; i < n; i++) { if (i + d < n) sum += a[i + d]; if (i - d - 1 >= 0) sum -= a[i - d - 1]; if (i >= 0) b[i] = (int)(sum / (2 * d + 1)); } memcpy(a, b, n * sizeof *a); } for (i = 0; i < n; i++) { int v = (a[i] + 2048) >> 12; o[i * st] = (o[i * st] & ~(0xFFUL << c)) | (DWORD)(v > 255 ? 255 : v) << c; } } }
}
static int blur(PIX *p, float sx, float sy)
{
    int w = p->at.r - p->at.l, h = p->at.b - p->at.t, i, d, *k, *acc; DWORD *o = (DWORD *)mem((DWORD)w * h * 4); k = (int *)mem(800 * 4); acc = (int *)mem((DWORD)(w > h ? w : h) * 8); if (!o || !k || !acc) { fre(o); fre(k); fre(acc); return 0; }
    for (d = 0; d < 2; d++) { float s = d ? sy : sx; int r = reach(s); double t = 0; if (r < 1) { memcpy(o, p->px, (DWORD)w * h * 4); } else { if (r <= 36) { for (i = -r; i <= r; i++) t += exp(-i * i / (2.0 * s * s)); for (i = 0; i <= r; i++) k[i] = (int)(exp(-i * i / (2.0 * s * s)) / t * 65536 + 0.5); }
            if (!d) for (i = 0; i < h; i++) line1(p->px + (DWORD)i * w, 1, o + (DWORD)i * w, w, k, r, acc); else for (i = 0; i < w; i++) line1(p->px + i, w, o + i, h, k, r, acc); } { DWORD *z = p->px; p->px = o; o = z; } }
    fre(o); fre(k); fre(acc); return 1;
}
static void cut(const PIX *p, const IR *n, DWORD *o) { int x, y; for (y = n->t; y < n->b; y++) for (x = n->l; x < n->r; x++) *o++ = px(p, x, y); }

/* ---- turned, scaled --------------------------------------------------------------------------------------------------------- */
static void mul3(const double *a, const double *b, double *o) { double r[9]; int i, j; for (i = 0; i < 3; i++) for (j = 0; j < 3; j++) r[i * 3 + j] = a[i * 3] * b[j] + a[i * 3 + 1] * b[3 + j] + a[i * 3 + 2] * b[6 + j]; memcpy(o, r, sizeof r); }
static int inv3(const double *m, double *o)
{ double d = m[0] * (m[4] * m[8] - m[5] * m[7]) - m[1] * (m[3] * m[8] - m[5] * m[6]) + m[2] * (m[3] * m[7] - m[4] * m[6]); if (fabs(d) < 1e-14) return 0; o[0] = (m[4] * m[8] - m[5] * m[7]) / d; o[1] = (m[2] * m[7] - m[1] * m[8]) / d; o[2] = (m[1] * m[5] - m[2] * m[4]) / d; o[3] = (m[5] * m[6] - m[3] * m[8]) / d; o[4] = (m[0] * m[8] - m[2] * m[6]) / d; o[5] = (m[2] * m[3] - m[0] * m[5]) / d; o[6] = (m[3] * m[7] - m[4] * m[6]) / d; o[7] = (m[1] * m[6] - m[0] * m[7]) / d; o[8] = (m[0] * m[4] - m[1] * m[3]) / d; return 1; }
static void of4(const double *x, double *m) { m[0] = x[0]; m[1] = x[1]; m[2] = x[3]; m[3] = x[4]; m[4] = x[5]; m[5] = x[7]; m[6] = x[12]; m[7] = x[13]; m[8] = x[15]; }          /* z = 0 */
static void mul4(const double *a, const double *b, double *o) { double r[16]; int i, j, k; for (i = 0; i < 4; i++) for (j = 0; j < 4; j++) for (r[i * 4 + j] = 0, k = 0; k < 4; k++) r[i * 4 + j] += a[i * 4 + k] * b[k * 4 + j]; memcpy(o, r, sizeof r); }
static void move4(double *m, double x, double y, double z) { double t[16]; memset(t, 0, sizeof t); t[0] = t[5] = t[10] = t[15] = 1; t[12] = x; t[13] = y; t[14] = z; mul4(m, t, m); }
static void turn4(double *m, int a, double deg) { double t[16], c = cos(deg * 0.017453292519943), s = sin(deg * 0.017453292519943); int i = (a + 1) % 3, j = (a + 2) % 3; memset(t, 0, sizeof t); t[0] = t[5] = t[10] = t[15] = 1; t[i * 5] = t[j * 5] = c; t[i * 4 + j] = s; t[j * 4 + i] = -s; mul4(m, t, m); }
static int matrix(const EF *e, double *m, int *ip, int *hard)          /* rows: x, y, 1 times the matrix */
{
    double x[16]; int i; memset(m, 0, 72); m[0] = m[4] = m[8] = 1; *ip = 1; *hard = 0; switch (e->id) {
    case F_SCALE: m[0] = F(e, 0, 0); m[4] = F(e, 0, 1); m[6] = F(e, 1, 0) * (1 - m[0]); m[7] = F(e, 1, 1) * (1 - m[4]); *ip = I(e, 2); *hard = I(e, 3); return 1;
    case F_2DAFFINETRANSFORM: m[0] = F(e, 2, 0); m[1] = F(e, 2, 1); m[3] = F(e, 2, 2); m[4] = F(e, 2, 3); m[6] = F(e, 2, 4); m[7] = F(e, 2, 5); *ip = I(e, 0); *hard = I(e, 1); return 1;
    case F_3DTRANSFORM: for (i = 0; i < 16; i++) x[i] = F(e, 2, i); of4(x, m); *ip = I(e, 0); *hard = I(e, 1); return 1;
    case F_3DPERSPECTIVETRANSFORM: { double p[16], d = F(e, 2, 0); memset(x, 0, sizeof x); x[0] = x[5] = x[10] = x[15] = 1; move4(x, F(e, 4, 0) - F(e, 6, 0), F(e, 4, 1) - F(e, 6, 1), F(e, 4, 2) - F(e, 6, 2)); for (i = 0; i < 3; i++) turn4(x, i, F(e, 7, i)); move4(x, F(e, 6, 0) + F(e, 5, 0) - F(e, 3, 0), F(e, 6, 1) + F(e, 5, 1) - F(e, 3, 1), F(e, 6, 2) + F(e, 5, 2)); memset(p, 0, sizeof p); p[0] = p[5] = p[10] = p[15] = 1; if (d > 0) p[11] = -1 / d; mul4(x, p, x); move4(x, F(e, 3, 0), F(e, 3, 1), 0); of4(x, m); *ip = I(e, 0); *hard = I(e, 1); return 1; }
    } return 0;
}
static IR through(const double *m, IR a)
{
    double q[4][2], x0 = 1e30, y0 = 1e30, x1 = -1e30, y1 = -1e30; int i; if (none(&a)) return a; q[0][0] = q[3][0] = a.l; q[1][0] = q[2][0] = a.r; q[0][1] = q[1][1] = a.t; q[2][1] = q[3][1] = a.b;
    for (i = 0; i < 4; i++) { double w = q[i][0] * m[2] + q[i][1] * m[5] + m[8], x = q[i][0] * m[0] + q[i][1] * m[3] + m[6], y = q[i][0] * m[1] + q[i][1] * m[4] + m[7]; if (w < 1e-6) return ALL; x /= w; y /= w; if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; } if (x1 - x0 < 1e-6 || y1 - y0 < 1e-6) { memset(&a, 0, sizeof a); return a; } return ir(x0, y0, x1, y1);
}

/* ---- one pixel after the other --------------------------------------------------------------------------------------------- */
static void rows3(float *c, const float *m, float t) { float r = c[0], g = c[1], b = c[2]; int i; for (i = 0; i < 3; i++) { float v = r * m[i * 3] + g * m[i * 3 + 1] + b * m[i * 3 + 2]; c[i] += (v - c[i]) * t; } }
static float table(const EF *e, int i, float v, int steps)
{ int n = (int)(e->p[i].n / 4), k; float t; if (n < 1) return v; if (v < 0) v = 0; if (v > 1) v = 1; if (steps) { k = (int)(v * n); return F(e, i, k >= n ? n - 1 : k); } if (n == 1) return F(e, i, 0); t = v * (n - 1); k = (int)t; if (k >= n - 1) return F(e, i, n - 1); return F(e, i, k) + (F(e, i, k + 1) - F(e, i, k)) * (t - k); }
static int pixels(const EF *e, const IR *n, DWORD *o, const IR *b)          /* 0: not such an effect */
{
    int w = n->r - n->l, h = n->b - n->t, x, y, i, k; float m[9]; DWORD last = 0, res = 0; int have = 0; if (e->id == F_SATURATION) { float s = F(e, 0, 0); static const float L[3] = { 0.213f, 0.715f, 0.072f }; for (i = 0; i < 9; i++) m[i] = L[i % 3] * (1 - s) + (i % 4 ? 0 : s); }
    if (e->id == F_HUEROTATION) { double a = F(e, 0, 0) * 0.017453292519943, c = cos(a), s = sin(a); static const float A[9] = { 0.213f, 0.715f, 0.072f, 0.213f, 0.715f, 0.072f, 0.213f, 0.715f, 0.072f }, C[9] = { 0.787f, -0.715f, -0.072f, -0.213f, 0.285f, -0.072f, -0.213f, -0.715f, 0.928f }, S[9] = { -0.213f, -0.715f, 0.928f, 0.143f, 0.140f, -0.283f, -0.787f, 0.715f, 0.072f }; for (i = 0; i < 9; i++) m[i] = (float)(A[i] + C[i] * c + S[i] * s); }
    if (e->id == F_SEPIA) { static const float P[9] = { 0.393f, 0.769f, 0.189f, 0.349f, 0.686f, 0.168f, 0.272f, 0.534f, 0.131f }; memcpy(m, P, sizeof m); }
    for (y = 0; y < h; y++) for (x = 0; x < w; x++, o++) {
        float c[4]; DWORD q = *o; if (have && q == last && e->id != F_VIGNETTE) { *o = res; continue; } un(q, c); last = q; switch (e->id) {
        case F_COLORMATRIX: { float z[4], r[4]; int st = I(e, 1) == 2; memcpy(z, c, 16); if (!st) for (i = 0; i < 3; i++) z[i] *= c[3]; for (i = 0; i < 4; i++) r[i] = z[0] * F(e, 0, i) + z[1] * F(e, 0, 4 + i) + z[2] * F(e, 0, 8 + i) + z[3] * F(e, 0, 12 + i) + F(e, 0, 16 + i); if (st) *o = pm(r); else { int a = b8(r[3]); for (i = 0; i < 3; i++) { k = b8(r[i]); r[i] = (float)(k > a ? a : k); } *o = pk((int)r[2], (int)r[1], (int)r[0], a); } break; }
        case F_OPACITY: *o = sc(q, b8(F(e, 0, 0))); break; case F_TINT: for (i = 0; i < 4; i++) c[i] *= F(e, 0, i); *o = pm(c); break;
        case F_SATURATION: case F_HUEROTATION: rows3(c, m, 1); *o = pm(c); break; case F_SEPIA: rows3(c, m, F(e, 0, 0)); *o = pm(c); break;
        case F_GRAYSCALE: c[0] = c[1] = c[2] = c[0] * 0.299f + c[1] * 0.587f + c[2] * 0.114f; *o = pm(c); break; case F_INVERT: for (i = 0; i < 3; i++) c[i] = 1 - c[i]; *o = pm(c); break;
        case F_BRIGHTNESS: { float wx = F(e, 0, 0), wy = F(e, 0, 1), bx = F(e, 1, 0), by = F(e, 1, 1); for (i = 0; i < 3; i++) { float v = c[i]; c[i] = v < bx ? (bx > 0 ? v * by / bx : by) : v <= wx ? (wx > bx ? by + (v - bx) * (wy - by) / (wx - bx) : wy) : wx < 1 ? wy + (v - wx) * (1 - wy) / (1 - wx) : wy; } *o = pm(c); break; }
        case F_CONTRAST: { float s = F(e, 0, 0); s = s >= 0 ? 1 + s * 2 : 1 + s; for (i = 0; i < 3; i++) c[i] = (c[i] - 0.5f) * s + 0.5f; *o = pm(c); break; } case F_EXPOSURE: { float s = (float)pow(2, F(e, 0, 0)); for (i = 0; i < 3; i++) c[i] *= s; *o = pm(c); break; }
        case F_POSTERIZE: for (i = 0; i < 3; i++) { int z = I(e, i); if (z < 2) z = 2; k = (int)(c[i] * z); if (k >= z) k = z - 1; c[i] = (float)k / (z - 1); } *o = pm(c); break;
        case F_TEMPERATURETINT: { float t = F(e, 0, 0), u = F(e, 1, 0); c[0] *= 1 + t * 0.3f + u * 0.1f; c[1] *= 1 - u * 0.2f; c[2] *= 1 - t * 0.3f + u * 0.1f; *o = pm(c); break; }
        case F_VIGNETTE: { double W = (b->r - b->l) / 2.0, H = (b->b - b->t) / 2.0, X = (n->l + x + 0.5 - b->l - W) / (W > 0 ? W : 1), Y = (n->t + y + 0.5 - b->t - H) / (H > 0 ? H : 1), R = sqrt(X * X + Y * Y) / 1.41421356, T = F(e, 1, 0), S = 1 - F(e, 2, 0), t = T > 0 ? (R - S) / T : R > S; if (t < 0) t = 0; if (t > 1) t = 1; t *= F(e, 0, 3); for (i = 0; i < 3; i++) c[i] += (float)((F(e, 0, i) - c[i]) * t); *o = pm(c); break; }
        case F_CHROMAKEY: { float d = 0, t = F(e, 1, 0), a; for (i = 0; i < 3; i++) { float z = (float)fabs(c[i] - F(e, 0, i)); if (z > d) d = z; } a = d <= t ? 0.0f : 1.0f; if (I(e, 3) && t > 0 && d > t && d < 2 * t) a = (d - t) / t; if (I(e, 2)) a = 1 - a; c[3] *= a; *o = pm(c); break; }
        case F_GAMMATRANSFER: for (i = 0; i < 4; i++) if (!I(e, i * 4 + 3)) c[i] = F(e, i * 4, 0) * (float)pow(c[i] < 0 ? 0 : c[i], F(e, i * 4 + 1, 0)) + F(e, i * 4 + 2, 0); *o = pm(c); break;
        case F_LINEARTRANSFER: for (i = 0; i < 4; i++) if (!I(e, i * 3 + 2)) c[i] = F(e, i * 3 + 1, 0) * c[i] + F(e, i * 3, 0); *o = pm(c); break;
        case F_TABLETRANSFER: case F_DISCRETETRANSFER: for (i = 0; i < 4; i++) if (!I(e, i * 2 + 1)) c[i] = table(e, i * 2, c[i], e->id == F_DISCRETETRANSFER); *o = pm(c); break;
        case F_LUMINANCETOALPHA: { float a = (c[0] * 0.2125f + c[1] * 0.7154f + c[2] * 0.0721f) * c[3]; *o = pk(0, 0, 0, b8(a)); break; }
        case F_PREMULTIPLY: *o = pk((int)((q & 255) * (q >> 24) / 255), (int)((q >> 8 & 255) * (q >> 24) / 255), (int)((q >> 16 & 255) * (q >> 24) / 255), (int)(q >> 24)); break; case F_UNPREMULTIPLY: *o = pk(b8(c[2]), b8(c[1]), b8(c[0]), (int)(q >> 24)); break;
        case F_OPACITYMETADATA: case F_DPICOMPENSATION: case F_COLORMANAGEMENT: case F_HISTOGRAM: return 1;          /* (a colour context cannot be made here: from the usual colours to the usual colours) */
        default: return 0; } res = *o; have = 1;
    }
    return 1;
}
/* does nothing become something? (then the output has no end) */
static int endless(const EF *e) { switch (e->id) { case F_COLORMATRIX: return F(e, 0, 19) > 0; case F_GAMMATRANSFER: return !I(e, 15) && (F(e, 14, 0) > 0 || (F(e, 13, 0) == 0 && F(e, 12, 0) > 0)); case F_LINEARTRANSFER: return !I(e, 11) && F(e, 9, 0) > 0; case F_TABLETRANSFER: case F_DISCRETETRANSFER: return !I(e, 7) && e->p[6].n >= 4 && F(e, 6, 0) > 0; } return 0; }

/* ---- two pictures ------------------------------------------------------------------------------------------------------------ */
static float lum(const float *c) { return c[0] * 0.3f + c[1] * 0.59f + c[2] * 0.11f; } static float satu(const float *c) { float a = c[0], b = c[0]; int i; for (i = 1; i < 3; i++) { if (c[i] < a) a = c[i]; if (c[i] > b) b = c[i]; } return b - a; }
static void setlum(float *c, float l) { float d = l - lum(c), a, b, L; int i; for (i = 0; i < 3; i++) c[i] += d; L = lum(c); a = b = c[0]; for (i = 1; i < 3; i++) { if (c[i] < a) a = c[i]; if (c[i] > b) b = c[i]; } if (a < 0) for (i = 0; i < 3; i++) c[i] = L + (c[i] - L) * L / (L - a); if (b > 1) for (i = 0; i < 3; i++) c[i] = L + (c[i] - L) * (1 - L) / (b - L); }
static void setsat(float *c, float s) { float a = c[0], b = c[0]; int i; for (i = 1; i < 3; i++) { if (c[i] < a) a = c[i]; if (c[i] > b) b = c[i]; } for (i = 0; i < 3; i++) c[i] = b > a ? (c[i] - a) * s / (b - a) : 0; }
static float one(int m, float d, float s)                    /* d under, s above */
{
    float v; switch (m) { case 0: return d * s; case 1: return d + s - d * s; case 2: return d < s ? d : s; case 3: return d > s ? d : s; case 5: return d >= 1 ? 1 : s <= 0 ? 0 : (v = 1 - (1 - d) / s) < 0 ? 0 : v; case 6: return (v = d + s - 1) < 0 ? 0 : v; case 9: return d <= 0 ? 0 : s >= 1 ? 1 : (v = d / (1 - s)) > 1 ? 1 : v; case 10: return (v = d + s) > 1 ? 1 : v;
    case 11: return d < 0.5f ? 2 * d * s : 1 - 2 * (1 - d) * (1 - s); case 12: return s <= 0.5f ? d - (1 - 2 * s) * d * (1 - d) : d + (2 * s - 1) * ((d <= 0.25f ? ((16 * d - 12) * d + 4) * d : (float)sqrt(d)) - d); case 13: return s < 0.5f ? 2 * d * s : 1 - 2 * (1 - d) * (1 - s); case 14: return s < 0.5f ? one(5, d, 2 * s) : one(9, d, 2 * s - 1); case 15: return (v = d + 2 * s - 1) < 0 ? 0 : v > 1 ? 1 : v;
    case 16: return s < 0.5f ? (d < 2 * s ? d : 2 * s) : (d > 2 * s - 1 ? d : 2 * s - 1); case 17: return d + s >= 1 ? 1.0f : 0.0f; case 18: return (float)fabs(d - s); case 19: return d + s - 2 * d * s; case 24: return (v = d - s) < 0 ? 0 : v; case 25: return s <= 0 ? 1 : (v = d / s) > 1 ? 1 : v; } return s;
}
static DWORD blend(int m, DWORD D, DWORD S)
{
    float d[4], s[4], r[4]; int i; un(D, d); un(S, s); if (d[3] <= 0) return S; if (s[3] <= 0) return D; if (m == 4) return (DWORD)rand() % 255 < (S >> 24) ? pm((s[3] = 1, s)) : D;
    if (m == 7 || m == 8) memcpy(r, (lum(s) < lum(d)) == (m == 7) ? s : d, 12); else if (m >= 20 && m <= 23) { if (m == 20) { memcpy(r, s, 12); setsat(r, satu(d)); setlum(r, lum(d)); } else if (m == 21) { memcpy(r, d, 12); setsat(r, satu(s)); setlum(r, lum(d)); } else if (m == 22) { memcpy(r, s, 12); setlum(r, lum(d)); } else { memcpy(r, d, 12); setlum(r, lum(s)); } } else for (i = 0; i < 3; i++) r[i] = one(m, d[i], s[i]);
    { float a = d[3] + s[3] - d[3] * s[3]; for (i = 0; i < 3; i++) r[i] = (s[i] * s[3] * (1 - d[3]) + d[i] * d[3] * (1 - s[3]) + r[i] * d[3] * s[3]) / a; r[3] = a; return pm(r); }
}

/* ---- noise, by the book of SVG ---------------------------------------------------------------------------------------------- */
typedef struct { int l[514]; float g[4][514][2]; } NOI;
static long rnd(long s) { s = 16807 * (s % 127773) - 2836 * (s / 127773); return s <= 0 ? s + 2147483647L : s; }
static void seed(NOI *t, long s) { int i, j, k; if (s <= 0) s = -(s % 2147483646L) + 1; if (s > 2147483646L) s = 2147483646L; for (k = 0; k < 4; k++) for (i = 0; i < 256; i++) { double z; t->l[i] = i; for (j = 0; j < 2; j++) t->g[k][i][j] = (float)((s = rnd(s)) % 512 - 256) / 256; z = sqrt(t->g[k][i][0] * t->g[k][i][0] + t->g[k][i][1] * t->g[k][i][1]); if (z > 0) for (j = 0; j < 2; j++) t->g[k][i][j] /= (float)z; } while (--i) { k = t->l[i]; j = (int)((s = rnd(s)) % 256); t->l[i] = t->l[j]; t->l[j] = k; } for (i = 0; i < 258; i++) { t->l[256 + i] = t->l[i]; for (k = 0; k < 4; k++) for (j = 0; j < 2; j++) t->g[k][256 + i][j] = t->g[k][i][j]; } }
static float noise2(const NOI *t, int c, float x, float y)
{ int bx0, bx1, by0, by1, i, j; float rx0, rx1, ry0, ry1, sx, sy, a, b, u, v; const float *q; x += 4096; y += 4096; bx0 = (int)x; rx0 = x - bx0; rx1 = rx0 - 1; bx1 = (bx0 + 1) & 255; bx0 &= 255; by0 = (int)y; ry0 = y - by0; ry1 = ry0 - 1; by1 = (by0 + 1) & 255; by0 &= 255; i = t->l[bx0]; j = t->l[bx1]; sx = rx0 * rx0 * (3 - 2 * rx0); sy = ry0 * ry0 * (3 - 2 * ry0); q = t->g[c][t->l[i + by0]]; u = rx0 * q[0] + ry0 * q[1]; q = t->g[c][t->l[j + by0]]; v = rx1 * q[0] + ry0 * q[1]; a = u + sx * (v - u); q = t->g[c][t->l[i + by1]]; u = rx0 * q[0] + ry1 * q[1]; q = t->g[c][t->l[j + by1]]; v = rx1 * q[0] + ry1 * q[1]; b = u + sx * (v - u); return a + sy * (b - a); }

/* ---- how far an output goes, and its pixels ---------------------------------------------------------------------------------- */
static IR rc4(const EF *e, int i) { return ir(F(e, i, 0), F(e, i, 1), F(e, i, 2), F(e, i, 3)); }
static int spread(const EF *e, int *x, int *y)               /* by how many pixels an output looks over the edge of its input */
{
    *x = *y = 0; switch (e->id) { case F_GAUSSIANBLUR: case F_SHADOW: *x = *y = reach(F(e, 0, 0)); return 1; case F_DIRECTIONALBLUR: { double a = F(e, 1, 0) * 0.017453292519943; int r = reach(F(e, 0, 0)); *x = (int)ceil(fabs(cos(a)) * r - 0.001); *y = (int)ceil(fabs(sin(a)) * r - 0.001); return 1; } case F_MORPHOLOGY: *x = I(e, 1) / 2; *y = I(e, 2) / 2; return 1; case F_CONVOLVEMATRIX: *x = I(e, 2); *y = I(e, 3); return 1; case F_EMBOSS: case F_SHARPEN: *x = *y = 1; return 1; case F_EDGEDETECTION: *x = *y = 1 + reach(F(e, 1, 0)); return 1; } return 0;
}
static int light(int id) { return id >= F_DISTANTDIFFUSE && id <= F_SPOTSPECULAR; }
static int hardp(const EF *e) { return e->id == F_GAUSSIANBLUR ? I(e, 2) : e->id == F_DIRECTIONALBLUR ? I(e, 3) : e->id == F_CONVOLVEMATRIX ? I(e, 9) : 0; }
static IR extent(EF *e, int deep)
{
    IR b, z; int i, x, y, ip, hard; double m[9]; memset(&z, 0, sizeof z); b = e->ni ? ext_of(e->in[0], deep) : z; if (endless(e)) return ALL; if (matrix(e, m, &ip, &hard)) return through(m, b);
    if (spread(e, &x, &y)) return hardp(e) || e->id == F_EMBOSS || e->id == F_SHARPEN || e->id == F_EDGEDETECTION || (e->id == F_MORPHOLOGY && !I(e, 0)) ? b : wide(b, x, y);
    switch (e->id) {
    case F_FLOOD: return ALL; case F_CROP: return both(b, rc4(e, 0)); case F_ATLAS: return both(b, rc4(e, 0)); case F_BORDER: case F_TILE: return none(&b) ? b : ALL; case F_TURBULENCE: return ir(F(e, 0, 0), F(e, 0, 1), F(e, 0, 0) + (double)F(e, 1, 0), F(e, 0, 1) + (double)F(e, 1, 1));
    case F_COMPOSITE: { int k = I(e, 0); for (i = 1; i < e->ni; i++) { IR s = ext_of(e->in[i], deep); switch (k) { case 2: case 3: b = both(b, s); break; case 4: case 7: case 10: b = s; break; case 5: case 6: case 12: break; default: b = either(b, s); } } return b; }
    case F_BLEND: case F_CROSSFADE: return e->ni > 1 ? either(b, ext_of(e->in[1], deep)) : b; case F_ALPHAMASK: return e->ni > 1 ? both(b, ext_of(e->in[1], deep)) : z;
    case F_ARITHMETICCOMPOSITE: { IR s = e->ni > 1 ? ext_of(e->in[1], deep) : z; if (F(e, 0, 3) > 0) return ALL; if (!F(e, 0, 1) && !F(e, 0, 2)) return both(b, s); if (!F(e, 0, 1)) return b; if (!F(e, 0, 2)) return s; return either(b, s); }
    case F_DISPLACEMENTMAP: { int k = (int)ceil(fabs(F(e, 0, 0)) / 2); return wide(b, k, k); }
    case F_BITMAPSOURCE: { void *s; int w, h; DWORD *p; memcpy(&s, e->p[0].d, 4); if (!s || !rexsh_d2_wic(s, &w, &h, &p)) return z; fre(p); if (I(e, 5) >= 5) { i = w; w = h; h = i; } return ir(0, 0, w * F(e, 1, 0), h * F(e, 1, 1)); }
    } return b;
}
static int wrap(int v, int n, int how) { if (n < 1) return 0; if (how == 0) return v < 0 ? 0 : v >= n ? n - 1 : v; if (how == 1) { v %= n; return v < 0 ? v + n : v; } v %= 2 * n; if (v < 0) v += 2 * n; return v < n ? v : 2 * n - 1 - v; }
static float alph(const PIX *p, int x, int y) { return (px(p, x, y) >> 24) / 255.0f; }
static float grey(DWORD q) { return ((q >> 16 & 255) * 0.299f + (q >> 8 & 255) * 0.587f + (q & 255) * 0.114f) / 255; }
static int work(EF *e, const IR *n, DWORD *o, int deep)
{
    PIX p, q; int w = n->r - n->l, h = n->b - n->t, x, y, i, ip, hard, ok = 1, rx, ry; double m[9], v[9]; IR in; if (w <= 0 || h <= 0) return 1; p.px = q.px = NULL;
    if (matrix(e, m, &ip, &hard)) {
        if (!inv3(m, v)) return 1; in = through(v, *n); in = both(wide(in, 2, 2), wide(ext_of(e->in[0], deep), 2, 2)); if (none(&in)) return 1; if (!take(e, 0, in, hard, &p, deep)) { fre(p.px); return 0; }
        for (y = 0; y < h; y++) for (x = 0; x < w; x++) { double X = n->l + x + 0.5, Y = n->t + y + 0.5, W = X * v[2] + Y * v[5] + v[8]; if (W > 1e-9) *o = at(&p, (X * v[0] + Y * v[3] + v[6]) / W, (X * v[1] + Y * v[4] + v[7]) / W, ip); o++; } fre(p.px); return 1;
    }
    if (spread(e, &rx, &ry)) {
        hard = hardp(e) || e->id == F_EMBOSS || e->id == F_SHARPEN || e->id == F_EDGEDETECTION; if (!take(e, 0, wide(*n, rx, ry), hard, &p, deep)) { fre(p.px); return 0; } switch (e->id) {
        case F_GAUSSIANBLUR: ok = blur(&p, F(e, 0, 0), F(e, 0, 0)); cut(&p, n, o); break;
        case F_SHADOW: { float c[4]; ok = blur(&p, F(e, 0, 0), F(e, 0, 0)); cut(&p, n, o); for (i = 0; i < 4; i++) c[i] = F(e, 1, i); { DWORD k = pm(c); for (i = 0; i < w * h; i++) o[i] = sc(k, (int)(o[i] >> 24)); } break; }
        case F_DIRECTIONALBLUR: { double a = F(e, 1, 0) * 0.017453292519943, C = cos(a), S = -sin(a); float s = F(e, 0, 0); int r = reach(s); if (fabs(S) < 1e-4) { ok = blur(&p, s, 0); cut(&p, n, o); break; } if (fabs(C) < 1e-4) { ok = blur(&p, 0, s); cut(&p, n, o); break; }
            { double *k = (double *)mem((r + 1) * 8), t = 0; int st = r > 60 ? r / 30 : 1; if (!k) { ok = 0; break; } for (i = -r; i <= r; i += st) t += exp(-(double)i * i / (2.0 * s * s)); for (i = 0; i <= r; i++) k[i] = s > 0 ? exp(-(double)i * i / (2.0 * s * s)) / t : 1; for (y = 0; y < h; y++) for (x = 0; x < w; x++) { double A = 0, B = 0, G = 0, R = 0; for (i = -r; i <= r; i += st) { DWORD z = at(&p, n->l + x + 0.5 + i * C, n->t + y + 0.5 + i * S, 1); double g = k[i < 0 ? -i : i]; if (!z) continue; A += (z >> 24) * g; R += (z >> 16 & 255) * g; G += (z >> 8 & 255) * g; B += (z & 255) * g; } *o++ = pk((int)(B + 0.5), (int)(G + 0.5), (int)(R + 0.5), (int)(A + 0.5)); } fre(k); } break; }
        case F_MORPHOLOGY: { int big = I(e, 0), X, Y, a = I(e, 1), b = I(e, 2); for (y = n->t; y < n->b; y++) for (x = n->l; x < n->r; x++) { DWORD z = big ? 0 : 0xFFFFFFFFUL; for (Y = y - b / 2; Y < y - b / 2 + (b < 1 ? 1 : b); Y++) for (X = x - a / 2; X < x - a / 2 + (a < 1 ? 1 : a); X++) { DWORD g = px(&p, X, Y); for (i = 0; i < 32; i += 8) { DWORD s = g >> i & 255, t = z >> i & 255; if (big ? s > t : s < t) z = (z & ~(0xFFUL << i)) | s << i; } } *o++ = z; } break; }
        case F_CONVOLVEMATRIX: { int kx = I(e, 2), ky = I(e, 3), keep = I(e, 8), X, Y; float dv = F(e, 5, 0), bi = F(e, 6, 0); if (dv == 0) dv = 1; for (y = n->t; y < n->b; y++) for (x = n->l; x < n->r; x++) { float s[4], c[4]; memset(s, 0, sizeof s); for (Y = 0; Y < ky; Y++) for (X = 0; X < kx; X++) { float k = F(e, 4, Y * kx + X); DWORD g; if (!k) continue; g = px(&p, x + (kx - 1) / 2 - X - (int)F(e, 7, 0), y + (ky - 1) / 2 - Y - (int)F(e, 7, 1)); if (keep) un(g, c); else { c[0] = (g >> 16 & 255) / 255.0f; c[1] = (g >> 8 & 255) / 255.0f; c[2] = (g & 255) / 255.0f; c[3] = (g >> 24) / 255.0f; } for (i = 0; i < 4; i++) s[i] += c[i] * k; } for (i = 0; i < 4; i++) s[i] = s[i] / dv + bi; if (keep) { s[3] = alph(&p, x, y); *o++ = pm(s); } else { int a = b8(s[3]), z[3]; for (i = 0; i < 3; i++) { z[i] = b8(s[i]); if (z[i] > a) z[i] = a; } *o++ = pk(z[2], z[1], z[0], a); } } break; }
        case F_EMBOSS: { double a = F(e, 1, 0) * 0.017453292519943, C = cos(a), S = -sin(a); float H = F(e, 0, 0); for (y = n->t; y < n->b; y++) for (x = n->l; x < n->r; x++) { double g = 0.5 + H * (grey(at(&p, x + 0.5 + C, y + 0.5 + S, 1)) - grey(at(&p, x + 0.5 - C, y + 0.5 - S, 1))); float c[4]; c[0] = c[1] = c[2] = (float)g; c[3] = alph(&p, x, y); *o++ = pm(c); } break; }
        case F_SHARPEN: { float s = F(e, 0, 0), t = F(e, 1, 0); for (y = n->t; y < n->b; y++) for (x = n->l; x < n->r; x++) { float c[4], d[4], z[4]; int k; un(px(&p, x, y), c); memset(z, 0, sizeof z); for (k = 0; k < 4; k++) { un(px(&p, x + (k == 0) - (k == 1), y + (k == 2) - (k == 3)), d); for (i = 0; i < 3; i++) z[i] += d[i] / 4; } for (i = 0; i < 3; i++) { float g = c[i] - z[i]; if (fabs(g) >= t) c[i] += g * s * 0.4f; } *o++ = pm(c); } break; }
        case F_EDGEDETECTION: { float k = I(e, 2) ? 1.0f : 2.0f, s = F(e, 0, 0); if (F(e, 1, 0) > 0) ok = blur(&p, F(e, 1, 0), F(e, 1, 0)); for (y = n->t; y < n->b; y++) for (x = n->l; x < n->r; x++) { float gx = 0, gy = 0, g, c[4]; for (i = -1; i <= 1; i++) { float f = i ? 1.0f : k; gx += f * (grey(px(&p, x + 1, y + i)) - grey(px(&p, x - 1, y + i))); gy += f * (grey(px(&p, x + i, y + 1)) - grey(px(&p, x + i, y - 1))); } g = (float)sqrt(gx * gx + gy * gy) * s; un(px(&p, x, y), c); if (I(e, 3)) for (i = 0; i < 3; i++) c[i] += g; else c[0] = c[1] = c[2] = g; *o++ = pm(c); } break; }
        } fre(p.px); return ok;
    }
    if (light(e->id)) {
        int spec = e->id == F_DISTANTSPECULAR || e->id == F_POINTSPECULAR || e->id == F_SPOTSPECULAR, dist = e->id <= F_DISTANTSPECULAR, spot = e->id >= F_SPOTDIFFUSE, b = dist ? 2 : spot ? 4 : 1; float ex = spec ? F(e, b, 0) : 1, kc = F(e, b + spec, 0), ss = F(e, b + spec + 1, 0), L[3], P[3], T[3]; double az = F(e, 0, 0) * 0.017453292519943, el = F(e, 1, 0) * 0.017453292519943;
        if (!take(e, 0, wide(*n, 1, 1), 1, &p, deep)) { fre(p.px); return 0; } for (i = 0; i < 3; i++) { P[i] = F(e, 0, i); T[i] = F(e, 1, i); } if (dist) { L[0] = (float)(cos(az) * cos(el)); L[1] = (float)(sin(az) * cos(el)); L[2] = (float)sin(el); }
        for (y = n->t; y < n->b; y++) for (x = n->l; x < n->r; x++) {
            float N[3], l, f = 1, d, c[4]; N[0] = N[1] = 0; for (i = -1; i <= 1; i++) { float g = i ? 1.0f : 2.0f; N[0] -= g * (alph(&p, x + 1, y + i) - alph(&p, x - 1, y + i)); N[1] -= g * (alph(&p, x + i, y + 1) - alph(&p, x + i, y - 1)); } N[0] *= ss / 4; N[1] *= ss / 4; N[2] = 1; l = (float)sqrt(N[0] * N[0] + N[1] * N[1] + 1); for (i = 0; i < 3; i++) N[i] /= l;
            if (!dist) { L[0] = P[0] - x; L[1] = P[1] - y; L[2] = P[2] - ss * alph(&p, x, y); l = (float)sqrt(L[0] * L[0] + L[1] * L[1] + L[2] * L[2]); if (l > 0) for (i = 0; i < 3; i++) L[i] /= l; } if (spot) { float s[3], z = 0; s[0] = T[0] - P[0]; s[1] = T[1] - P[1]; s[2] = T[2] - P[2]; l = (float)sqrt(s[0] * s[0] + s[1] * s[1] + s[2] * s[2]); if (l > 0) for (i = 0; i < 3; i++) z -= L[i] * s[i] / l; f = z <= 0 || z < cos(F(e, 3, 0) * 0.017453292519943) ? 0 : (float)pow(z, F(e, 2, 0)); }
            if (spec) { float H[3]; H[0] = L[0]; H[1] = L[1]; H[2] = L[2] + 1; l = (float)sqrt(H[0] * H[0] + H[1] * H[1] + H[2] * H[2]); d = l > 0 ? (N[0] * H[0] + N[1] * H[1] + N[2] * H[2]) / l : 0; d = d > 0 ? (float)pow(d, ex) : 0; } else d = N[0] * L[0] + N[1] * L[1] + N[2] * L[2]; if (d < 0) d = 0; for (i = 0; i < 3; i++) c[i] = kc * d * f * F(e, b + spec + 2, i);
            if (spec) { int z[3], a = 0; for (i = 0; i < 3; i++) { z[i] = b8(c[i]); if (z[i] > a) a = z[i]; } *o++ = pk(z[2], z[1], z[0], a); } else { c[3] = 1; *o++ = pm(c); }
        } fre(p.px); return 1;
    }
    switch (e->id) {
    case F_FLOOD: { float c[4]; DWORD k; for (i = 0; i < 4; i++) c[i] = F(e, 0, i); k = pm(c); for (i = 0; i < w * h; i++) o[i] = k; return 1; }
    case F_CROP: case F_ATLAS: { IR c = both(*n, rc4(e, 0)); if (none(&c)) return 1; ok = take(e, 0, c, 0, &p, deep); if (ok) cut(&p, n, o); fre(p.px); return ok; }
    case F_BORDER: case F_TILE: { IR b = ext_of(e->in[0], deep); int a = 1, c = 1; if (e->id == F_TILE) b = rc4(e, 0); else { a = I(e, 0); c = I(e, 1); } if (none(&b)) return 1; if (b.r - b.l >= INF || b.b - b.t >= INF) return ask(e->in[0], n, o, deep); ok = take(e, 0, b, 0, &p, deep); if (ok && p.px) for (y = 0; y < h; y++) for (x = 0; x < w; x++) *o++ = px(&p, b.l + wrap(n->l + x - b.l, b.r - b.l, a), b.t + wrap(n->t + y - b.t, b.b - b.t, c)); fre(p.px); return ok; }
    case F_COMPOSITE: ok = take(e, 0, *n, 0, &p, deep); if (ok) memcpy(o, p.px, (DWORD)w * h * 4); fre(p.px); for (i = 1; ok && i < e->ni; i++) { IR b = ext_of(e->in[i], deep); int k = I(e, 0); ok = take(e, i, *n, 0, &q, deep); if (ok) for (y = 0; y < h; y++) for (x = 0; x < w; x++) { DWORD j = (DWORD)y * w + x; if (k == 11 && (n->l + x < b.l || n->l + x >= b.r || n->t + y < b.t || n->t + y >= b.b)) continue; o[j] = rexsh_d2_comp(o[j], q.px[j], k); } fre(q.px); } return ok;
    case F_BLEND: case F_CROSSFADE: case F_ALPHAMASK: case F_ARITHMETICCOMPOSITE: ok = take(e, 0, *n, 0, &p, deep) & take(e, 1, *n, 0, &q, deep); if (ok) for (i = 0; i < w * h; i++) { DWORD d = p.px[i], s = q.px[i]; if (e->id == F_BLEND) o[i] = blend(I(e, 0), d, s); else if (e->id == F_CROSSFADE) o[i] = mix(s, d, (int)(F(e, 0, 0) * 256)); else if (e->id == F_ALPHAMASK) o[i] = sc(d, (int)(s >> 24)); else { int z[4], k; for (k = 0; k < 4; k++) { float D = (d >> k * 8 & 255) / 255.0f, S = (s >> k * 8 & 255) / 255.0f; z[k] = b8(F(e, 0, 0) * S * D + F(e, 0, 1) * S + F(e, 0, 2) * D + F(e, 0, 3)); } for (k = 0; k < 3; k++) if (z[k] > z[3]) z[k] = z[3]; o[i] = pk(z[0], z[1], z[2], z[3]); } } fre(p.px); fre(q.px); return ok;
    case F_DISPLACEMENTMAP: { int k = (int)ceil(fabs(F(e, 0, 0)) / 2) + 1, cx = I(e, 1), cy = I(e, 2); float s = F(e, 0, 0); ok = take(e, 0, wide(*n, k, k), 0, &p, deep) & take(e, 1, *n, 0, &q, deep); if (ok) for (y = 0; y < h; y++) for (x = 0; x < w; x++) { float c[4]; un(q.px[(DWORD)y * w + x], c); if (q.px[(DWORD)y * w + x] >> 24 == 0) c[0] = c[1] = c[2] = 0; *o++ = at(&p, n->l + x + 0.5 + s * (c[cx & 3] - 0.5), n->t + y + 0.5 + s * (c[cy & 3] - 0.5), 1); } fre(p.px); fre(q.px); return ok; }
    case F_TURBULENCE: { NOI *t = (NOI *)mem(sizeof *t); int oc = I(e, 3), tur = I(e, 5), k; if (!t) return 0; seed(t, I(e, 4)); for (y = 0; y < h; y++) for (x = 0; x < w; x++) { float c[4]; for (i = 0; i < 4; i++) { float X = (n->l + x) * F(e, 2, 0), Y = (n->t + y) * F(e, 2, 1), g = 1, s = 0; for (k = 0; k < oc && k < 16; k++) { float z = noise2(t, i, X, Y); s += (tur ? (float)fabs(z) : z) / g; X *= 2; Y *= 2; g *= 2; } c[i] = tur ? s : (s + 1) / 2; } *o++ = pm(c); } fre(t); return 1; }
    case F_BITMAPSOURCE: { void *s; int W, H, r = I(e, 5); double sx = F(e, 1, 0), sy = F(e, 1, 1); memcpy(&s, e->p[0].d, 4); if (!s || sx <= 0 || sy <= 0 || !rexsh_d2_wic(s, &W, &H, &p.px)) return 0; p.at = ir(0, 0, W, H); for (y = 0; y < h; y++) for (x = 0; x < w; x++, o++) { double X = (n->l + x + 0.5) / sx, Y = (n->t + y + 0.5) / sy, A = X, B = Y; switch (r) { case 2: A = W - X; break; case 3: A = W - X; B = H - Y; break; case 4: B = H - Y; break; case 5: A = Y; B = X; break; case 6: A = Y; B = H - X; break; case 7: A = W - Y; B = H - X; break; case 8: A = W - Y; B = X; break; } *o = at(&p, A, B, I(e, 2) && (sx != 1 || sy != 1)); } fre(p.px); return 1; }
    }
    ok = take(e, 0, *n, 0, &p, deep); if (ok) { IR b = ext_of(e->in[0], deep); memcpy(o, p.px, (DWORD)w * h * 4); ok = pixels(e, n, o, &b); if (!endless(e)) for (y = 0; y < h; y++) for (x = 0; x < w; x++) if (n->l + x < b.l || n->l + x >= b.r || n->t + y < b.t || n->t + y >= b.b) o[(DWORD)y * w + x] = 0; } fre(p.px); return ok;
}
int rexsh_d2_fx(void *img) { return img && *(void **)img == (void *)V_OUT; }
void rexsh_d2_fxsize(void *img, IR *b) { *b = ext_of(img, 0); }
int rexsh_d2_fxbits(void *img, const IR *n, DWORD *o) { return ask(img, n, o, 0); }

/* ---- the object ------------------------------------------------------------------------------------------------------------------- */
static const GUID U = { 0, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }, PROPS = { 0x483473D7, 0xCD46, 0x4F9D, { 0x9D, 0x3A, 0x31, 0x12, 0xAA, 0x80, 0x15, 0x9D } }, EFF = { 0x28211A43, 0x7D89, 0x476F, { 0x81, 0x81, 0x2D, 0x61, 0x59, 0xB2, 0x20, 0xAD } }, IMG = { 0x65019F75, 0x8DA2, 0x497C, { 0xB3, 0x2C, 0xDF, 0xA3, 0x4E, 0x48, 0xED, 0xE6 } }, RES = { 0x2CD90691, 0x12E2, 0x11DC, { 0x9F, 0xED, 0x00, 0x11, 0x43, 0xA0, 0x55, 0xF9 } };
#define SAME(a, b) (!memcmp(a, &(b), 16))
static ULONG WINAPI x_add(EF *e) { return (ULONG)(InterlockedIncrement(&e->ref), e->ref); }
static ULONG WINAPI x_rel(EF *e)
{ LONG n = InterlockedDecrement(&e->ref); int i; if (n > 0) return (ULONG)e->ref; if (n < 0) return 0; e->ref = 0x40000000; for (i = 0; i < e->ni; i++) rele(e->in[i]); for (i = 0; i < e->np; i++) { if ((e->p[i].type == 'U' || e->p[i].type == 'C') && e->p[i].d) rele(*(void **)e->p[i].d); fre(e->p[i].d); } rele(e->fac); fre(e->in); fre(e); return 0; }
static HRESULT WINAPI x_qi(EF *e, const GUID *i, void **o) { if (!o) return E_POINTER; *o = NULL; if (SAME(i, U) || SAME(i, PROPS) || SAME(i, EFF)) *o = e; else if (SAME(i, IMG) || SAME(i, RES)) *o = &e->out; else return E_NOINTERFACE; x_add(e); return S_OK; }
typedef struct { void *const *v; EF *e; } OU;
static HRESULT WINAPI y_qi(OU *u, const GUID *i, void **o) { if (!o) return E_POINTER; *o = NULL; if (!SAME(i, U) && !SAME(i, IMG) && !SAME(i, RES)) return E_NOINTERFACE; *o = u; x_add(u->e); return S_OK; }
static ULONG WINAPI y_add(OU *u) { return x_add(u->e); } static ULONG WINAPI y_rel(OU *u) { return x_rel(u->e); }
static void WINAPI y_fac(OU *u, void **f) { addr(u->e->fac); *f = u->e->fac; }
static void *const V_OUT[4] = { (void *)y_qi, (void *)y_add, (void *)y_rel, (void *)y_fac };
#define SYS 0x80000000UL
static UINT WINAPI x_count(EF *e) { return (UINT)e->np; }
static const char *const SN[] = { "CLSID", "DisplayName", "Author", "Category", "Description", "Inputs", "Cached", "Precision", "MinInputs", "MaxInputs" }; static const char ST[] = "GSSSSAbeuu";
static const char *nameof(EF *e, UINT i) { return i >= SYS ? (i - SYS < 10 ? SN[i - SYS] : NULL) : i < (UINT)e->np ? e->p[i].name : NULL; }
static HRESULT WINAPI x_name(EF *e, UINT i, WCHAR *s, UINT n) { const char *a = nameof(e, i); UINT k; if (!a) return 0x88990029L; if (!s || n <= strlen(a)) return 0x8007007AL; for (k = 0; (s[k] = (WCHAR)(BYTE)a[k]) != 0; k++) ; return S_OK; }
static UINT WINAPI x_nlen(EF *e, UINT i) { const char *a = nameof(e, i); return a ? (UINT)strlen(a) : 0; }
static int typeof_(EF *e, UINT i) { if (i >= SYS) { if (i - SYS > 9) return 0; switch (ST[i - SYS]) { case 'G': return 13; case 'S': return 1; case 'A': return 12; default: return hr_type(ST[i - SYS]); } } return i < (UINT)e->np ? hr_type(e->p[i].type) : 0; }
static int WINAPI x_type(EF *e, UINT i) { return typeof_(e, i); }
static UINT WINAPI x_index(EF *e, const WCHAR *s) { UINT i, k; for (i = 0; s && i < (UINT)e->np + 10; i++) { UINT z = i < (UINT)e->np ? i : SYS + i - (UINT)e->np; const char *a = nameof(e, z); for (k = 0; a[k] && s[k] == (WCHAR)(BYTE)a[k]; k++) ; if (!a[k] && !s[k]) return z; } return 0xFFFFFFFFUL; }
static HRESULT WINAPI x_set(EF *e, UINT i, int t, const BYTE *v, UINT n)
{
    PR *p; BYTE *d; if (i >= SYS) return i - SYS == 6 || i - SYS == 7 ? S_OK : i - SYS < 10 ? E_INVALIDARG : 0x88990029L; if (i >= (UINT)e->np) return 0x88990029L; p = &e->p[i]; if (t && t != hr_type(p->type) && !(t == 3 && p->type == 'e')) return E_INVALIDARG; if (n && !v) return E_INVALIDARG;
    if (e->id == F_HISTOGRAM && i == 2) return E_INVALIDARG; if (p->type == 'B') { if ((d = (BYTE *)mem(n)) == NULL) return E_OUTOFMEMORY; if (n) memcpy(d, v, n); fre(p->d); p->d = d; p->n = n; return S_OK; } if (n != p->n) return E_INVALIDARG;
    if (p->type == 'U' || p->type == 'C') { void *q; memcpy(&q, v, 4); addr(q); rele(*(void **)p->d); memcpy(p->d, &q, 4); return S_OK; } memcpy(p->d, v, n); return S_OK;
}
static HRESULT WINAPI x_setn(EF *e, const WCHAR *s, int t, const BYTE *v, UINT n) { return x_set(e, x_index(e, s), t, v, n); }
static UINT WINAPI x_size(EF *e, UINT i) { if (i >= SYS) { const char *s; if (i - SYS > 9) return 0; if (i == SYS) return 16; s = i - SYS == 1 ? FX[e->id].name : "Microsoft Corporation"; return ST[i - SYS] == 'S' ? (UINT)(strlen(s) + 1) * 2 : 4; } if (e->id == F_HISTOGRAM && i == 2) return (UINT)I(e, 0) * 4; return i < (UINT)e->np ? e->p[i].n : 0; }
static HRESULT WINAPI x_get(EF *e, UINT i, int t, BYTE *v, UINT n)
{
    UINT z = x_size(e, i), k; DWORD d; if (typeof_(e, i) == 0) return 0x88990029L; if (t && t != typeof_(e, i) && !(t == 3 && typeof_(e, i) == 11)) return E_INVALIDARG; if (!v) return E_INVALIDARG; if (n < z || (n > z && typeof_(e, i) != 1)) return E_INVALIDARG;
    if (i >= SYS) { i -= SYS; if (!i) { memcpy(v, &FX[e->id].id, 16); return S_OK; } if (ST[i] == 'S') { const char *s = i == 1 ? FX[e->id].name : "Microsoft Corporation"; for (k = 0; k < z / 2; k++) ((WCHAR *)v)[k] = (WCHAR)(BYTE)s[k]; return S_OK; } d = i == 5 ? (DWORD)e->ni : i == 8 ? (DWORD)FX[e->id].lo : i == 9 ? (DWORD)FX[e->id].hi : 0; memcpy(v, &d, 4); return S_OK; }
    if (e->id == F_HISTOGRAM && i == 2) { int bins = I(e, 0), ch = I(e, 1), c; IR b = ext_of(e->ni ? e->in[0] : NULL, 0); float *f = (float *)v; PIX p; memset(v, 0, z); if (bins < 2 || none(&b) || b.r - b.l > 8192 || b.b - b.t > 8192 || !take(e, 0, b, 0, &p, 0)) return S_OK; c = (b.r - b.l) * (b.b - b.t); for (k = 0; k < (UINT)c; k++) { float q[4]; int g; un(p.px[k], q); g = (int)(q[ch & 3] * bins); f[g >= bins ? bins - 1 : g] += 1.0f / c; } fre(p.px); return S_OK; }
    memcpy(v, e->p[i].d, z); if (e->p[i].type == 'U' || e->p[i].type == 'C') addr(*(void **)v); return S_OK;
}
static HRESULT WINAPI x_getn(EF *e, const WCHAR *s, int t, BYTE *v, UINT n) { return x_get(e, x_index(e, s), t, v, n); }
static HRESULT WINAPI x_sub(EF *e, UINT i, void **o) { (void)e; (void)i; if (o) *o = NULL; return 0x8899002BL; }          /* D2DERR_NO_SUBPROPERTIES */
static void WINAPI x_input(EF *e, UINT i, void *img, BOOL again) { (void)again; if (i >= (UINT)e->ni) return; addr(img); rele(e->in[i]); e->in[i] = img; }
static HRESULT WINAPI x_ninput(EF *e, UINT n) { void **q; int i; if (n < (UINT)FX[e->id].lo || n > (UINT)(FX[e->id].hi == 99 ? 4096 : FX[e->id].hi)) return E_INVALIDARG; if ((q = (void **)mem(n * 4)) == NULL) return E_OUTOFMEMORY; for (i = 0; i < e->ni; i++) if (i < (int)n) q[i] = e->in[i]; else rele(e->in[i]); fre(e->in); e->in = q; e->ni = (int)n; return S_OK; }
static void WINAPI x_ginput(EF *e, UINT i, void **o) { if (!o) return; *o = i < (UINT)e->ni ? e->in[i] : NULL; addr(*o); }
static UINT WINAPI x_ginputs(EF *e) { return (UINT)e->ni; }
static void WINAPI x_output(EF *e, void **o) { if (!o) return; *o = &e->out; x_add(e); }
static void *const V_EF[] = { (void *)x_qi, (void *)x_add, (void *)x_rel, (void *)x_count, (void *)x_name, (void *)x_nlen, (void *)x_type, (void *)x_index, (void *)x_setn, (void *)x_set, (void *)x_getn, (void *)x_get, (void *)x_size, (void *)x_sub, (void *)x_input, (void *)x_ninput, (void *)x_ginput, (void *)x_ginputs, (void *)x_output };
HRESULT rexsh_d2_effect(void *fac, const GUID *id, void **o)
{
    int i; EF *e; char b[60]; if (!o || !id) return E_INVALIDARG; *o = NULL; for (i = 0; i < (int)(sizeof FX / sizeof FX[0]); i++) if (SAME(id, FX[i].id)) {
        if ((e = (EF *)mem(sizeof *e)) == NULL) return E_OUTOFMEMORY; e->v = V_EF; e->ref = 1; e->out.v = V_OUT; e->out.e = e; e->id = i; e->fac = fac; addr(fac); e->ni = i == F_COMPOSITE ? 2 : FX[i].lo; e->in = (void **)mem((DWORD)(e->ni + 1) * 4); values(e, FX[i].p); if (!e->in) { x_rel(e); return E_OUTOFMEMORY; } *o = e; return S_OK; }
    wsprintfA(b, "{%08lX-%04X-%04X-%02X%02X...}", id->Data1, id->Data2, id->Data3, id->Data4[0], id->Data4[1]); rexsh_trace("Direct2D: an effect is not there", b, 0, 0); return (HRESULT)0x88990028L;
}
