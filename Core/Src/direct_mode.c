/*
 * direct_mode.c
 *
 *  Created on: 27 de jan. de 2026
 *      Author: ferna
 */
#include "main.h"
#include "rhemabal.h"
#include "direct_mode.h"

#include <stdint.h>
#include <math.h>
#include <string.h>


float cosLUT[N_SAMPLES_PER_REV], sinLUT[N_SAMPLES_PER_REV];
OrderCtx orderCtx;
float Work[N_SAMPLES_PER_REV];
OrderSmoothState smoothA;         // 1 estado por canal
OrderSmoothState smoothB;         // 1 estado por canal

static inline float wrap_0_360(float deg) {
    while (deg < 0.0f) deg += 360.0f;
    while (deg >= 360.0f) deg -= 360.0f;
    return deg;
}

// ============================================================
// 4) Inicialização LUT (mantém nome)
// ============================================================

void Order_Init(OrderCtx *ctx, int N, float *cosLUT, float *sinLUT) {
    ctx->N = N;
    ctx->cosLUT = cosLUT;
    ctx->sinLUT = sinLUT;

    for (int n = 0; n < N; n++) {
        float ang = 2.0f * (float)M_PI * (float)n / (float)N;
        cosLUT[n] = cosf(ang);
        sinLUT[n] = sinf(ang);
    }
}

// ============================================================
// 5) Reamostragem por volta + Remove DC
// ============================================================

static void ResampleLinear_Rev(const int16_t *in, int M, float *out, int N) {
    if (M < 2) {
        for (int i = 0; i < N; i++) out[i] = 0.0f;
        return;
    }

    const float scale = (float)(M - 1) / (float)(N - 1);

    for (int i = 0; i < N; i++) {
        float p = scale * (float)i;
        int j = (int)p;
        float frac = p - (float)j;

        if (j >= M - 1) {
            out[i] = (float)in[M - 1];
        } else {
            float a = (float)in[j];
            float b = (float)in[j + 1];
            out[i] = a + (b - a) * frac;
        }
    }
}

static void RemoveDC(float *x, int N) {
    float s = 0.0f;
    for (int i = 0; i < N; i++) s += x[i];
    float mean = s / (float)N;
    for (int i = 0; i < N; i++) x[i] -= mean;
}

// ============================================================
// 6) Cálculo genérico de bin k (1×, 2×, 3×...)
// ============================================================

static OrderBin ComputeOrderBin(const OrderCtx *ctx, const float *x, int k) {
    const int N = ctx->N;
    float I = 0.0f, Q = 0.0f;

    for (int n = 0; n < N; n++) {
        int idx = (k * n) % N;
        I += x[n] * ctx->cosLUT[idx];
        Q += x[n] * ctx->sinLUT[idx];
    }

    // Normalização: 2/N => amplitude pico do componente senoidal
    float scale = 2.0f / (float)N;
    I *= scale;
    Q *= scale;

    OrderBin out;
    out.I = I;
    out.Q = Q;
    out.amp = sqrtf(I * I + Q * Q);
    out.phase_deg = wrap_0_360(atan2f(Q, I) * (180.0f / (float)M_PI));
    return out;
}

// ============================================================
// 7) Média vetorial + coerência (mantém nome)
// ============================================================

AvgOrderResult Order_ComputeAvgBin(const OrderCtx *ctx,
		adc_type *buf,
                                  uint32_t *rev_start_idx,
                                  int rev_count,
                                  int skipStart,
                                  int skipEnd,
                                  int k)
{
    AvgOrderResult out = {0};
    const int N = ctx->N;
    float *work = Work;
    if (rev_count <= 0 || k <= 0) return out;
    if (skipStart < 0) skipStart = 0;
    if (skipEnd < 0) skipEnd = 0;
    if (skipStart + skipEnd >= rev_count) { skipStart = 0; skipEnd = 0; }

    int first = skipStart;
    int last  = rev_count - 1 - skipEnd;

    float I_sum = 0.0f, Q_sum = 0.0f;
    float mag_sum = 0.0f;
    int used = 0;

    for (int r = first; r <= last; r++) {
        int i0 = rev_start_idx[r];
        int i1 = rev_start_idx[r + 1];
        int M  = i1 - i0;
        if (M < 10) continue;

        ResampleLinear_Rev(&buf[i0], M, work, N);
        RemoveDC(work, N);

        OrderBin c = ComputeOrderBin(ctx, work, k);

        I_sum += c.I;
        Q_sum += c.Q;
        mag_sum += c.amp;
        used++;
    }

    out.used_revs = used;
    if (used <= 0) return out;

    // Média vetorial
    I_sum /= (float)used;
    Q_sum /= (float)used;

    out.I_avg = I_sum;   // <<< importante para suavização
    out.Q_avg = Q_sum;

    out.amp = sqrtf(I_sum * I_sum + Q_sum * Q_sum);
    out.phase_deg = wrap_0_360(atan2f(Q_sum, I_sum) * (180.0f / (float)M_PI));

    // Coerência: |sum C| / sum |C|
    // sum C = used*(I_sum + jQ_sum) porque I_sum/Q_sum já estão na média
    float sumC_mag = sqrtf((I_sum * used) * (I_sum * used) + (Q_sum * used) * (Q_sum * used));
    if (mag_sum > 1e-12f) out.coherence = sumC_mag / mag_sum;

    return out;
}

// ============================================================
// 8) Resumo 1× e 2× (mantém nome)
// ============================================================

OrderSummary Order_ComputeSummary_1x2x(const OrderCtx *ctx,
                                      adc_type *buf,
                                      uint32_t *rev_start_idx,
                                      int rev_count,
                                      int skipStart,
                                      int skipEnd)
{
    OrderSummary s;
    s.bin1 = Order_ComputeAvgBin(ctx, buf, rev_start_idx, rev_count, skipStart, skipEnd, 1);
    s.bin2 = Order_ComputeAvgBin(ctx, buf, rev_start_idx, rev_count, skipStart, skipEnd, 2);
    return s;
}

// ============================================================
// 9) Suavização (EMA) por I/Q (para UI)
// ============================================================

//static inline void OrderSmooth_Reset(OrderSmoothState *st) {
//    st->I1_f = st->Q1_f = 0.0f;
//    st->I2_f = st->Q2_f = 0.0f;
//    st->initialized = 0;
//}

/**
 * Atualiza EMA no vetor complexo e devolve amplitude/fase suavizadas.
 *
 * alpha: 0..1 (ex: 0.2)
 * coh_gate: só atualiza filtro se coerência >= coh_gate (ex: 0.80)
 * hold_on_low_coh: se 1, mantém último valor quando coerência baixa
 */
static OrderSmoothOut OrderSmooth_UpdateIQ(OrderSmoothState *st,
                                          float I1, float Q1, float coh1,
                                          float I2, float Q2, float coh2,
                                          float alpha,
                                          float coh_gate,
                                          int hold_on_low_coh)
{
    OrderSmoothOut out = {0};

    if (alpha < 0.0f) alpha = 0.0f;
    if (alpha > 1.0f) alpha = 1.0f;

    if (!st->initialized) {
        st->I1_f = I1; st->Q1_f = Q1;
        st->I2_f = I2; st->Q2_f = Q2;
        st->initialized = 1;
    } else {
        // Bin1
        if (coh1 >= coh_gate || !hold_on_low_coh) {
            st->I1_f = (1.0f - alpha) * st->I1_f + alpha * I1;
            st->Q1_f = (1.0f - alpha) * st->Q1_f + alpha * Q1;
        }
        // Bin2
        if (coh2 >= coh_gate || !hold_on_low_coh) {
            st->I2_f = (1.0f - alpha) * st->I2_f + alpha * I2;
            st->Q2_f = (1.0f - alpha) * st->Q2_f + alpha * Q2;
        }
    }

    out.A1_smooth = sqrtf(st->I1_f * st->I1_f + st->Q1_f * st->Q1_f);
    out.PH1_smooth = wrap_0_360(atan2f(st->Q1_f, st->I1_f) * (180.0f / (float)M_PI));

    out.A2_smooth = sqrtf(st->I2_f * st->I2_f + st->Q2_f * st->Q2_f);
    out.PH2_smooth = wrap_0_360(atan2f(st->Q2_f, st->I2_f) * (180.0f / (float)M_PI));

    return out;
}

static inline int is_finite_f(float x) {
    return (x == x) && (x > -3.4e38f) && (x < 3.4e38f);
}

static inline float ang_diff_deg(float a, float b) {
    float d = a - b;
    while (d > 180.0f) d -= 360.0f;
    while (d < -180.0f) d += 360.0f;
    return d;
}

/**
 * Função "pronta" para uso prático:
 * Recebe o OrderSummary (RAW) e gera um OrderSmoothOut (para UI),
 * sem alterar nenhum cálculo RAW.
 */
OrderSmoothOut OrderSmooth_UpdateFromSummary(OrderSmoothState *st,
                                            const OrderSummary *raw,
                                            float alpha,
                                            float coh_gate,
                                            int hold_on_low_coh)
{
    // Usa I_avg/Q_avg (média vetorial) como entrada do filtro

	// Entradas I/Q do RAW (média vetorial)
	float I1 = raw->bin1.I_avg, Q1 = raw->bin1.Q_avg, coh1 = raw->bin1.coherence;
	float I2 = raw->bin2.I_avg, Q2 = raw->bin2.Q_avg, coh2 = raw->bin2.coherence;

	// Se I/Q não são finitos, não atualiza (evita lixo)
	if (!is_finite_f(I1) || !is_finite_f(Q1)) {
		// devolve o que tiver (ou zero) sem corromper estado
		OrderSmoothOut out = {0};
		out.A1_smooth = sqrtf(st->I1_f*st->I1_f + st->Q1_f*st->Q1_f);
		out.PH1_smooth = wrap_0_360(atan2f(st->Q1_f, st->I1_f) * (180.0f / (float)M_PI));
		out.A2_smooth = sqrtf(st->I2_f*st->I2_f + st->Q2_f*st->Q2_f);
		out.PH2_smooth = wrap_0_360(atan2f(st->Q2_f, st->I2_f) * (180.0f / (float)M_PI));
		return out;
	}

	// Calcula RAW amp/fase diretamente do I/Q (para comparar)
	float A1_raw = sqrtf(I1*I1 + Q1*Q1);
	float PH1_raw = wrap_0_360(atan2f(Q1, I1) * (180.0f / (float)M_PI));

	// Regras de "snap" (reancorar) se o filtro estiver muito divergente
	// (útil após troca de ganho/rotor ou se o gate segurou valor velho)
	if (st->initialized) {
		float A1_s = sqrtf(st->I1_f*st->I1_f + st->Q1_f*st->Q1_f);
		float PH1_s = wrap_0_360(atan2f(st->Q1_f, st->I1_f) * (180.0f / (float)M_PI));

		float dphi = fabsf(ang_diff_deg(PH1_s, PH1_raw));
		// Se coerência é alta e mesmo assim a fase diverge muito, ou amplitude muito diferente: snap
		if ((coh1 >= 0.85f && dphi > 90.0f) ||
			(A1_raw > 1e-6f && (A1_s > 2.0f*A1_raw || A1_s < 0.5f*A1_raw))) {
			st->I1_f = I1;
			st->Q1_f = Q1;
			// Opcional: também snap do bin2
			if (is_finite_f(I2) && is_finite_f(Q2)) {
				st->I2_f = I2;
				st->Q2_f = Q2;
			}
		}
	}

	return OrderSmooth_UpdateIQ(st,
	                                I1, Q1, coh1,
	                                I2, Q2, coh2,
	                                alpha, coh_gate, hold_on_low_coh);

//	return OrderSmooth_UpdateIQ(st,
//                                raw->bin1.I_avg, raw->bin1.Q_avg, raw->bin1.coherence,
//                                raw->bin2.I_avg, raw->bin2.Q_avg, raw->bin2.coherence,
//                                alpha, coh_gate, hold_on_low_coh);
}

// ============================================================
// 10) Exemplo de uso (cole no seu firmware como guia)
// ============================================================
/*
USO TÍPICO NO SEU FIRMWARE:

#define N_PER_REV   1800
#define MAX_REVS    12
#define BUF_MAX     (N_PER_REV * MAX_REVS)

static int16_t adcBuf[BUF_MAX];
static int rev_start_idx[MAX_REVS + 1];  // você já preenche com os índices do pulso
static int revs_collected;               // 10..12

static float cosLUT[N_PER_REV];
static float sinLUT[N_PER_REV];
static float work[N_PER_REV];            // workspace reamostragem

static OrderCtx ctx;
static OrderSmoothState smoothA;         // 1 estado por canal

void init_once(void) {
    Order_Init(&ctx, N_PER_REV, cosLUT, sinLUT);
    // Inicializa suavização
    // (opcional) reseta
    // OrderSmooth_Reset(&smoothA);
}

void process_after_adc_full(void) {
    int skipStart = 2;
    int skipEnd   = 2;

    // 1) RAW para cálculo e envio
    OrderSummary raw = Order_ComputeSummary_1x2x(&ctx,
                                                 adcBuf,
                                                 rev_start_idx,
                                                 revs_collected,
                                                 skipStart,
                                                 skipEnd,
                                                 work);

    // 2) SMOOTH apenas para UI (não altera RAW)
    float alpha = 0.20f;    // ajuste: 0.1 mais suave, 0.3 mais rápido
    float gate  = 0.80f;    // só suaviza quando coerência >= 0.80
    int hold    = 1;        // mantém último se coerência cair

    OrderSmoothOut ui = OrderSmooth_UpdateFromSummary(&smoothA, &raw, alpha, gate, hold);

    // 3) O que enviar ao PC (sugestão):
    // - Para cálculo de balanceamento: RAW
    //   raw.bin1.amp, raw.bin1.phase_deg, raw.bin1.coherence
    // - Para diagnóstico: raw.bin2.amp, raw.bin2.phase_deg, raw.bin2.coherence
    // - Para display bonito: ui.A1_smooth, ui.PH1_smooth (e opcional ui.A2_smooth)

    // Exemplo de payload ASCII:
    // "RPM=...,A1=...,PH1=...,COH1=...,A2=...,PH2=...,COH2=...,A1S=...,PH1S=...\r\n"
}
*/
