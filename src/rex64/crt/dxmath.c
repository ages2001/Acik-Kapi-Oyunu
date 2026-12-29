/* RetroExtender - REX64: REXDX.DLL as 64-bit code: functions GCC makes calls of and MSVCRT.DLL has not   by the Retro Driver Consortium (initial development: ages2001), GPL-2.0 */
double sin(double); double cos(double); double pow(double, double);
void sincos(double v, double *s, double *c) { double a = sin(v); *c = cos(v); *s = a; }
void sincosf(float v, float *s, float *c) { float a = (float)sin(v); *c = (float)cos(v); *s = a; }
double exp2(double v) { return pow(2.0, v); }
float exp2f(float v) { return (float)pow(2.0, v); }
