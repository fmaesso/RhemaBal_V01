/*
 * direct_mode.h
 *
 *  Created on: 27 de jan. de 2026
 *      Author: ferna
 */

#ifndef INC_DIRECT_MODE_H_
#define INC_DIRECT_MODE_H_

#include "main.h"
#include "rhemabal.h"

#define N_SAMPLES_PER_REV   1800
#define MAX_REVS    		12
#define BUF_MAX     		(N_SAMPLES_PER_REV * MAX_REVS)


typedef struct {
    float I;
    float Q;
    float amp;
    float phase_deg;   // 0..360
} OrderBin;

typedef struct {
    // Resultado médio vetorial do bin escolhido
    float amp;
    float phase_deg;     // 0..360
    float coherence;     // 0..1 (|sum C| / sum |C|)
    int used_revs;

    // >>> ADIÇÃO para suavização e debug (não muda nomes de funções)
    float I_avg;         // I médio vetorial do bin (após média por voltas)
    float Q_avg;         // Q médio vetorial do bin
} AvgOrderResult;

typedef struct {
    AvgOrderResult bin1; // 1×
    AvgOrderResult bin2; // 2×
} OrderSummary;

typedef struct {
    int N;          // pontos por volta após reamostragem (ex: 1800)
    float *cosLUT;  // tamanho N: cos(2πn/N)
    float *sinLUT;  // tamanho N: sin(2πn/N)
} OrderCtx;

// ============================================================
// 2) Tipos de dados - SUAVIZAÇÃO (para UI)
// ============================================================

typedef struct {
    float I1_f, Q1_f;
    float I2_f, Q2_f;
    uint8_t initialized;
} OrderSmoothState;

typedef struct {
    float A1_smooth;
    float PH1_smooth; // 0..360
    float A2_smooth;
    float PH2_smooth; // 0..360
} OrderSmoothOut;

void Order_Init(OrderCtx *ctx, int N, float *cosLUT, float *sinLUT);

AvgOrderResult Order_ComputeAvgBin(const OrderCtx *ctx,
		adc_type *buf,
		uint32_t *rev_start_idx,
                                  int rev_count,
                                  int skipStart,
                                  int skipEnd,
                                  int k);

OrderSummary Order_ComputeSummary_1x2x(const OrderCtx *ctx,
		adc_type *buf,
                                      uint32_t *rev_start_idx,
                                      int rev_count,
                                      int skipStart,
                                      int skipEnd);

OrderSmoothOut OrderSmooth_UpdateFromSummary(OrderSmoothState *st,
                                            const OrderSummary *raw,
                                            float alpha,
                                            float coh_gate,
                                            int hold_on_low_coh);

//static inline void OrderSmooth_Reset(OrderSmoothState *st);
static inline void OrderSmooth_Reset(OrderSmoothState *st) {
    st->I1_f = st->Q1_f = 0.0f;
    st->I2_f = st->Q2_f = 0.0f;
    st->initialized = 0;
}


#endif /* INC_DIRECT_MODE_H_ */
