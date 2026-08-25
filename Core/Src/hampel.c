// ===== Hampel + EMA por canal (STM32H723) =====
// Canais: 0=A, 1=B
// - Fase: Hampel circular + EMA vetorial (seno/cosseno)
// - Amplitude: Hampel linear + EMA escalar
// Autor: você :)

#include <stdint.h>
#include <stdbool.h>
#include <math.h>
#include <string.h>
#include "main.h"

#ifndef HAMPEL_MAX_WINDOW_PHASE
#define HAMPEL_MAX_WINDOW_PHASE 31
#endif
#ifndef HAMPEL_MAX_WINDOW_AMP
#define HAMPEL_MAX_WINDOW_AMP   31
#endif

#define NCHAN 2  // 0=A, 1=B
static const float TWO = 6.2831853071795864769f;

// ---------- utilidades ----------

static inline void swapf(float *a, float *b){ float t=*a; *a=*b; *b=t; }

static int partition(float *arr, int left, int right, int pivotIndex){
    float pivot = arr[pivotIndex];
    swapf(&arr[pivotIndex], &arr[right]);
    int store = left;
    for(int i=left;i<right;i++){
        if(arr[i] < pivot){ swapf(&arr[i], &arr[store]); store++; }
    }
    swapf(&arr[right], &arr[store]);
    return store;
}

// k-ésimo menor (0-based). Modifica o array.
static float quickselect(float *a, int n, int k){
    int L=0, R=n-1;
    for(;;){
        if(L==R) return a[L];
        int p = L + (R-L)/2;
        p = partition(a, L, R, p);
        if(k==p) return a[k];
        if(k<p) R = p-1; else L = p+1;
    }
}

static float median_copy(const float *src, int n, float *tmp){
    for(int i=0;i<n;i++) tmp[i]=src[i];
    return quickselect(tmp, n, n/2);
}
static float mad_copy(const float *src, int n, float med, float *tmp){
    for(int i=0;i<n;i++) tmp[i]=fabsf(src[i]-med);
    return quickselect(tmp, n, n/2);
}

static inline float wrap_pi(float a){
//    const float PI=3.14159265358979323846f, TWO=6.2831853071795864769f;
    float w=fmodf(a + M_PI, TWO);
    if(w<0.0f){
    	w+= TWO;
    }
    return w - M_PI;
}
static inline float unwrap_to_ref(float ang, float ref){
    return ref + wrap_pi(ang - ref);
}

// mediana circular via “unwrap local” em torno da média circular
static float circ_median(const float *ang, int n){
    float S=0.0f, C=0.0f;
    for(int i=0;i<n;i++){ S+=sinf(ang[i]); C+=cosf(ang[i]); }
    float ref = atan2f(S, C);
    float tmp[HAMPEL_MAX_WINDOW_PHASE];
    for(int i=0;i<n;i++) tmp[i]=unwrap_to_ref(ang[i], ref);
    float m = quickselect(tmp, n, n/2);
    return wrap_pi(m);
}
static float circ_mad(const float *ang, int n, float med){
    float tmp[HAMPEL_MAX_WINDOW_PHASE];
    for(int i=0;i<n;i++) tmp[i]=fabsf(wrap_pi(ang[i]-med));
    return quickselect(tmp, n, n/2);
}

// ---------- estado ----------

typedef struct {
    // Fase
    float winPhase[NCHAN][HAMPEL_MAX_WINDOW_PHASE];
    uint16_t w_phase, count_phase[NCHAN], idx_phase[NCHAN];

    // EMA vetorial da fase (seno/cosseno)
    float ema_s[NCHAN], ema_c[NCHAN];
    bool  ema_phase_init[NCHAN];

    // Amplitude (armazenada como float no buffer de janela)
    float winAmp[NCHAN][HAMPEL_MAX_WINDOW_AMP];
    uint16_t w_amp, count_amp[NCHAN], idx_amp[NCHAN];

    // EMA escalar da amplitude
    float ema_amp[NCHAN];
    bool  ema_amp_init[NCHAN];

    // parâmetros
    float k_phase, k_amp;           // limiares Hampel
    float alpha_phase, alpha_amp;   // fatores EMA

    // saídas
    float   phase_f[NCHAN];   // rad (-pi,pi]
    int16_t amp_f[NCHAN];
} BalHampel;

static BalHampel g; // instância única

// ---------- API ----------

void bal_hampel_init(uint16_t w_phase, uint16_t w_amp,
                     float k_phase, float k_amp,
                     float alpha_phase, float alpha_amp)
{
    if(w_phase < 3) w_phase = 3;
    if((w_phase & 1u)==0u) w_phase++;
    if(w_phase > HAMPEL_MAX_WINDOW_PHASE) w_phase = (HAMPEL_MAX_WINDOW_PHASE | 1u);

    if(w_amp < 3) w_amp = 3;
    if((w_amp & 1u)==0u) w_amp++;
    if(w_amp > HAMPEL_MAX_WINDOW_AMP) w_amp = (HAMPEL_MAX_WINDOW_AMP | 1u);

    memset(&g, 0, sizeof(g));
    g.w_phase = w_phase;
    g.w_amp   = w_amp;

    g.k_phase = (k_phase > 0.0f) ? k_phase : 3.0f;
    g.k_amp   = (k_amp   > 0.0f) ? k_amp   : 3.0f;

    // limitar alpha em (0,1]
    if(!(alpha_phase > 0.0f && alpha_phase <= 1.0f)) alpha_phase = 0.25f;
    if(!(alpha_amp   > 0.0f && alpha_amp   <= 1.0f)) alpha_amp   = 0.25f;
    g.alpha_phase = alpha_phase;
    g.alpha_amp   = alpha_amp;

    for(int ch=0; ch<NCHAN; ch++){
        g.phase_f[ch] = 0.0f;
        g.amp_f[ch]   = 0;
        g.ema_phase_init[ch] = false;
        g.ema_amp_init[ch]   = false;
    }
}

// Atualiza UM canal de FASE (rad)
void bal_hampel_update_fase(uint8_t Canal, float fase_rad)
{
    if(Canal >= NCHAN) return;
    const int ch = (int)Canal;

    // Escreve na janela circular
    float a = wrap_pi(fase_rad);
    uint16_t idx = g.idx_phase[ch];
    g.winPhase[ch][idx] = a;

    if(g.count_phase[ch] < g.w_phase) g.count_phase[ch]++;
    g.idx_phase[ch] = (idx + 1u) % g.w_phase;

    int n = (int)g.count_phase[ch];

    // Warm-up: sem robustez ainda
    float out_hampel = a;
    if(n >= 3){
        // Copia janela na ordem temporal
        float wbuf[HAMPEL_MAX_WINDOW_PHASE];
        if(n < g.w_phase){
            for(int i=0;i<n;i++) wbuf[i] = g.winPhase[ch][i];
        }else{
            int p = g.idx_phase[ch]; // mais antigo
            for(int i=0;i<g.w_phase;i++){
                int j = p + i; if(j >= g.w_phase) j -= g.w_phase;
                wbuf[i] = g.winPhase[ch][j];
            }
            n = (int)g.w_phase;
        }

        // Hampel circular
        float med = circ_median(wbuf, n);
        float mad = circ_mad(wbuf, n, med);
        const float C = 1.4826f;
        float sigma = C * mad;
        if(sigma < 1e-12f) sigma = 1e-12f;

        float d = fabsf(wrap_pi(a - med));
        out_hampel = (d > g.k_phase * sigma) ? med : a;
    }

    // EMA vetorial (seno/cosseno)
    float s = sinf(out_hampel), c = cosf(out_hampel);
    if(!g.ema_phase_init[ch]){
        g.ema_s[ch] = s; g.ema_c[ch] = c;
        g.ema_phase_init[ch] = true;
    }else{
        float A = g.alpha_phase, B = 1.0f - A;
        g.ema_s[ch] = B * g.ema_s[ch] + A * s;
        g.ema_c[ch] = B * g.ema_c[ch] + A * c;
        // opcional: normalizar levemente p/ evitar drift
        float r = hypotf(g.ema_s[ch], g.ema_c[ch]);
        if(r > 1e-6f){ g.ema_s[ch]/=r; g.ema_c[ch]/=r; }
    }
//    g.phase_f[ch] = wrap_pi(atan2f(g.ema_s[ch], g.ema_c[ch]));
    g.phase_f[ch] = wrap_pi(atan2f(g.ema_s[ch], g.ema_c[ch])) * (180.0f / M_PI);
}

// Atualiza UM canal de AMPLITUDE (int16)
void bal_hampel_update_ampli(uint8_t Canal, int ampli)
{
    if(Canal >= NCHAN) return;
    const int ch = (int)Canal;

    // Escreve na janela circular como float
    float a = (float)ampli;
    uint16_t idx = g.idx_amp[ch];
    g.winAmp[ch][idx] = a;

    if(g.count_amp[ch] < g.w_amp) g.count_amp[ch]++;
    g.idx_amp[ch] = (idx + 1u) % g.w_amp;

    int n = (int)g.count_amp[ch];

    // Warm-up
    float out_hampel = a;
    if(n >= 3){
        float wbuf[HAMPEL_MAX_WINDOW_AMP];
        if(n < g.w_amp){
            for(int i=0;i<n;i++) wbuf[i] = g.winAmp[ch][i];
        }else{
            int p = g.idx_amp[ch];
            for(int i=0;i<g.w_amp;i++){
                int j = p + i; if(j >= g.w_amp) j -= g.w_amp;
                wbuf[i] = g.winAmp[ch][j];
            }
            n = (int)g.w_amp;
        }

        float tmp[HAMPEL_MAX_WINDOW_AMP];
        float med = median_copy(wbuf, n, tmp);
        float mad = mad_copy   (wbuf, n, med, tmp);
        const float C = 1.4826f;
        float sigma = C * mad; if(sigma < 1e-12f) sigma = 1e-12f;

        out_hampel = (fabsf(a - med) > g.k_amp * sigma) ? med : a;
    }

    // EMA escalar
    if(!g.ema_amp_init[ch]){
        g.ema_amp[ch] = out_hampel;
        g.ema_amp_init[ch] = true;
    }else{
        float A = g.alpha_amp, B = 1.0f - A;
        g.ema_amp[ch] = B * g.ema_amp[ch] + A * out_hampel;
    }

    // clamp e quantização
    float y = g.ema_amp[ch];
    if(y >  32767.0f) y =  32767.0f;
    if(y < -32768.0f) y = -32768.0f;
    g.amp_f[ch] = (int16_t)lrintf(y);
}

// Lê saídas atuais filtradas
void bal_hampel_get(float *phaseA_f, float *phaseB_f,
                    int16_t *ampA_f, int16_t *ampB_f)
{
    if(phaseA_f) *phaseA_f = g.phase_f[0];
    if(phaseB_f) *phaseB_f = g.phase_f[1];
    if(ampA_f)   *ampA_f   = g.amp_f[0];
    if(ampB_f)   *ampB_f   = g.amp_f[1];
}
