// Compile only this file for AVX. Match the baseline FIR tap ordering and
// eight-sample interpolation, so switching kernels preserves the waveform.
#include <immintrin.h>

namespace scene {
void convolveAVX(const float* samples,const float* current,const float* next,int taps,int count,float* output){
    int i=0;
    if(!next)for(;i+32<=count;i+=32){
        __m256 a=_mm256_setzero_ps(),b=a,c=a,d=a;
        for(int j=0;j<taps;++j){
            auto h=_mm256_set1_ps(current[j]);
            auto x=samples+i-j;
            a=_mm256_add_ps(a,_mm256_mul_ps(h,_mm256_loadu_ps(x)));
            b=_mm256_add_ps(b,_mm256_mul_ps(h,_mm256_loadu_ps(x+8)));
            c=_mm256_add_ps(c,_mm256_mul_ps(h,_mm256_loadu_ps(x+16)));
            d=_mm256_add_ps(d,_mm256_mul_ps(h,_mm256_loadu_ps(x+24)));
        }
        _mm256_store_ps(output+i,a);_mm256_store_ps(output+i+8,b);
        _mm256_store_ps(output+i+16,c);_mm256_store_ps(output+i+24,d);
    }
    for(;i<count;i+=8){
        float t=(i+8)/float(count);
        __m256 v=_mm256_setzero_ps();
        for(int j=0;j<taps;++j){
            float h=current[j];
            if(next)h+=t*(next[j]-h);
            v=_mm256_add_ps(v,_mm256_mul_ps(_mm256_set1_ps(h),_mm256_loadu_ps(samples+i-j)));
        }
        _mm256_store_ps(output+i,v);
    }
    _mm256_zeroupper();
}
}
