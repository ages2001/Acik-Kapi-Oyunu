typedef unsigned _BitInt(128) u128; typedef _BitInt(128) i128;
unsigned long long f(unsigned long long a, unsigned b, unsigned long long c, unsigned long long t){ i128 r=(((u128)a<<32)|b)-((u128)c<<32); if(r<0) return 0; return r/t; }
