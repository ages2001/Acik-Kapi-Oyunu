typedef struct { float *r; int n; const float *k; } T;
static const float tab[4] __attribute__((aligned(16))) = {1,2,3,4};
static float buf[64] __attribute__((aligned(16)));
__attribute__((force_align_arg_pointer)) void SM_(mad)(T *t) { int i; float *restrict o = t->r; for (i = 0; i < t->n; i++) { buf[i & 63] = o[i]; o[i] = o[i] * t->k[0] + tab[i & 3]; } }
__attribute__((force_align_arg_pointer)) int SM_(sel)(const char *p, int k) { switch (k) { case 0: return p[0]; case 1: return p[1] * 3; case 2: return p[2] + 7; case 3: return p[3] ^ 4; case 4: return p[4] << 2; case 5: return p[0] - p[1]; case 6: return p[9]; } return 0; }
