/*"
 * filtro_iir.c
 *
 *  Created on: Sep 22, 2025
 *      Author: ferna
 */

#include "main.h"
#include "filtros.h"
#include <math.h>
#include <stdlib.h>
#include "filtro_iir.h"

//extern adc_type ADCBuffer[MAX_ADC_BUFFER];

typedef struct {
	bal_filter_type a0, a1, a2;
	bal_filter_type b1, b2;
	bal_filter_type z1, z2; // estados
} Biquad;


typedef struct {
	float fs;
	bal_filter_type a0, a1, a2;  // feedforward
	bal_filter_type b1, b2;      // feedback
	bal_filter_type z1, z2;      // delay states
} BiquadNotch;

typedef struct {
	bal_filter_type a0, a1, a2; // feedforward
    bal_filter_type b1, b2;     // feedback
    bal_filter_type z1, z2;     // estados
} BiquadHP;

BiquadNotch notch[2];
Biquad filtro[2];
BiquadHP hp2[2];

extern TFiltro Filtro;


//************************************************************************************************

//Modelo ChatGPT

void biquad_hp_init(BiquadHP *f, bal_filter_type fs, bal_filter_type fc, bal_filter_type Q) {
    // usar double para intermediários
	bal_filter_type w0 = 2.0 * M_PI * (bal_filter_type)fc / (bal_filter_type)fs;
	bal_filter_type cosw0 = cos(w0);
	bal_filter_type sinw0 = sin(w0);
	bal_filter_type alpha = sinw0 / (2.0 * Q);

    // coeficientes analogos para HP butterworth-like transform
	bal_filter_type b0 =  (1.0 + cosw0) / 2.0;
	bal_filter_type b1 = -(1.0 + cosw0);
	bal_filter_type b2 =  (1.0 + cosw0) / 2.0;
	bal_filter_type a0 =   1.0 + alpha;
	bal_filter_type a1 =  -2.0 * cosw0;
	bal_filter_type a2 =   1.0 - alpha;

    // Normaliza
    f->a0 = (bal_filter_type)(b0 / a0);
    f->a1 = (bal_filter_type)(b1 / a0);
    f->a2 = (bal_filter_type)(b2 / a0);
    f->b1 = (bal_filter_type)(a1 / a0);
    f->b2 = (bal_filter_type)(a2 / a0);

    f->z1 = 0.0f;
    f->z2 = 0.0f;
}

// Processa amostra (Direct Form II Transposed)
bal_filter_type biquad_hp_process(BiquadHP *f, bal_filter_type in) {
	bal_filter_type out = in * f->a0 + f->z1;
    f->z1 = in * f->a1 + f->z2 - f->b1 * out;
    f->z2 = in * f->a2 - f->b2 * out;
    return out;
}

//void NotchNLMS_Init(NotchNLMS *n, bal_filter_type fs, bal_filter_type f0, bal_filter_type alpha, bal_filter_type leak, bal_filter_type eps) {
//    n->fs = fs;
//    n->f0 = f0;
//    n->alpha = alpha; // typical 0.05..0.5, tune
//    n->leak = leak;   // e.g. 0.99999
//    n->eps = eps > 0.0f ? eps : 1e-6f;
//    n->A = 0.0f; n->B = 0.0f;
//
//    bal_filter_type w0 = 2.0f * M_PI * f0 / fs;
//    bal_filter_type cosw0 = cosf(w0);
//    // recurrence: cos(nw) = 2 cos(w) cos((n-1)w) - cos((n-2)w)
//    n->w0_cos2 = 2.0f * cosw0;
//    // inicializa r sequence: r0 = cos(0)=1, r1 = cos(w)
//    n->r2 = 1.0f;         // r[n-2] <- cos(0)
//    n->r1 = cosw0;       // r[n-1] <- cos(w)
//    // sin sequence: sin(nw) can be generated similarly using phase-shift:
//    // sin(nw) = cos(nw - pi/2) so we can generate sin by shifting index, but easiest:
//    n->s2 = 0.0f;         // sin(0) = 0
//    n->s1 = sinf(w0);    // sin(w)
//}
//
//
////static inline bal_filter_type NotchNLMS_Process(NotchNLMS *n, bal_filter_type x) {
//bal_filter_type NotchNLMS_Process(NotchNLMS *n, bal_filter_type x) {
//    // gera referência cos_ref = cos(n*w0) usando recurrence
//	bal_filter_type r = n->w0_cos2 * n->r1 - n->r2; // cos(nw)
//    // gera sin by recurrence too:
//	bal_filter_type s = n->w0_cos2 * n->s1 - n->s2; // sin(nw)
//
//    // estimativa do hum
//	bal_filter_type hum = n->A * r + n->B * s;
//
//    // erro
//	bal_filter_type e = x - hum;
//
//    // potência instantânea aproximada da referência = r^2 + s^2
//	bal_filter_type refpow = r*r + s*s + n->eps;
//
//    // NLMS update com leak
//	bal_filter_type mu = n->alpha / refpow; // normalized step
//    // leak dos coeficientes
//    n->A = n->leak * n->A + mu * e * r;
//    n->B = n->leak * n->B + mu * e * s;
//
//    // shift recurrences
//    n->r2 = n->r1; n->r1 = r;
//    n->s2 = n->s1; n->s1 = s;
//
//    // retorno: sinal limpo
//    return e;
//}
//
//void NotchAdaptive_Init(NotchAdaptive *n, bal_filter_type fs, bal_filter_type f0, bal_filter_type mu) {
//    n->fs = fs;
//    n->f0 = f0;
//    n->mu = mu;
//    n->A = 0.0f;
//    n->B = 0.0f;
//    n->phase = 0.0f;
//    n->dphase = 2.0f * M_PI * f0 / fs;
//}
//
//// processa 1 amostra
//bal_filter_type NotchAdaptive_Process(NotchAdaptive *n, bal_filter_type x) {
//    // sinais de referência (60Hz sin/cos)
//	bal_filter_type cos_ref = cosf(n->phase);
//	bal_filter_type sin_ref = sinf(n->phase);
//
//    // estima o hum
//	bal_filter_type hum_est = n->A * cos_ref + n->B * sin_ref;
//
//    // erro = sinal real - estimativa
//	bal_filter_type e = x - hum_est;
//
//    // atualização LMS
//    n->A += 2.0f * n->mu * e * cos_ref;
//    n->B += 2.0f * n->mu * e * sin_ref;
//
//    // incrementa fase (wrap)
//    n->phase += n->dphase;
//    if (n->phase > 2.0f * M_PI)
//        n->phase -= 2.0f * M_PI;
//
//    return e; // saída "limpa"
//}
//

void biquad_notch_init(BiquadNotch *f, bal_filter_type fs, bal_filter_type f0, bal_filter_type Q)
{
	if(f->fs != fs){
		f->fs = fs;
		bal_filter_type w0 = 2.0f * M_PI * f0 / fs;
		bal_filter_type cosw0 = cosf(w0);
		bal_filter_type sinw0 = sinf(w0);
		bal_filter_type alpha = sinw0 / (2.0f * Q);

		// Coeficientes do IIR notch (Biquad)
		bal_filter_type b0 =  1.0f;
		bal_filter_type b1 = -2.0f * cosw0;
		bal_filter_type b2 =  1.0f;
		bal_filter_type a0 =  1.0f + alpha;
		bal_filter_type a1 = -2.0f * cosw0;
		bal_filter_type a2 =  1.0f - alpha;

		// Normalizar por a0
		f->a0 = b0 / a0;
		f->a1 = b1 / a0;
		f->a2 = b2 / a0;
		f->b1 = a1 / a0;
		f->b2 = a2 / a0;

		f->z1 = 0.0f;
		f->z2 = 0.0f;
	}
}

// Processa uma amostra
bal_filter_type biquad_notch_process(BiquadNotch *f, bal_filter_type in)
{
    // Direct Form II Transposed
	bal_filter_type out = in * f->a0 + f->z1;
    f->z1 = in * f->a1 + f->z2 - f->b1 * out;
    f->z2 = in * f->a2 - f->b2 * out;
    return out;
}



void biquad_bandpass_init(Biquad *filt, bal_filter_type fs, bal_filter_type f0, bal_filter_type Q) {
	bal_filter_type w0 = 2.0f * M_PI * f0 / fs;
	bal_filter_type alpha = sinf(w0) / (2.0f * Q);

	bal_filter_type b0 =   alpha;
	bal_filter_type b1 =   0.0f;
	bal_filter_type b2 =  -alpha;
	bal_filter_type a0 =   1.0f + alpha;
	bal_filter_type a1 =  -2.0f * cosf(w0);
	bal_filter_type a2 =   1.0f - alpha;

    // Normalização direta
    filt->a0 = b0 / a0;
    filt->a1 = b1 / a0;
    filt->a2 = b2 / a0;
    filt->b1 = a1 / a0;
    filt->b2 = a2 / a0;

    // --- Normalizar ganho em f0 ---
    bal_filter_type jw = cosf(w0);
    bal_filter_type num = filt->a0 * jw + filt->a1 + filt->a2 * jw;
    bal_filter_type den = 1.0f + filt->b1 * jw + filt->b2 * jw;
    bal_filter_type Hf0 = num / den;

    if (Hf0 != 0.0f) {
    	bal_filter_type g = 1.0f / Hf0;
        filt->a0 *= g;
        filt->a1 *= g;
        filt->a2 *= g;
    }

    filt->z1 = filt->z2 = 0.0f;
}

bal_filter_type biquad_process(Biquad *filt, bal_filter_type in) {
	bal_filter_type out = in * filt->a0 + filt->z1;
    filt->z1 = in * filt->a1 + filt->z2 - filt->b1 * out;
    filt->z2 = in * filt->a2 - filt->b2 * out;
    return out;
}


void GPT_Reseta_filtro(Biquad *filt){
	filt->z1 = filt->z2 = 0.0f;
}


//************************************************************************************************

//Modelo DEEP_SEEK

//void bandpass_filter_init(bandpass_filter_t *filter, bal_filter_type center_freq, bal_filter_type bandwidth, bal_filter_type sample_rate) {
//	bal_filter_type Q;
//
//    if (bandwidth > 0) {
//        Q = center_freq / bandwidth;  // Q = f0 / BW
//    } else {
//        Q = 10.0f;  // Valor padrão
//    }
//
//    bal_filter_type w0 = 2.0f * M_PI * center_freq / sample_rate;
//    bal_filter_type alpha = sinf(w0) / (2.0f * Q);
//    bal_filter_type cos_w0 = cosf(w0);
//
//    bal_filter_type b0 = alpha;
//    bal_filter_type b1 = 0.0f;
//    bal_filter_type b2 = -alpha;
//    bal_filter_type a0 = 1.0f + alpha;
//    bal_filter_type a1 = -2.0f * cos_w0;
//    bal_filter_type a2 = 1.0f - alpha;
//
//    // Normalizar coeficientes
//    filter->b0 = b0 / a0;
//    filter->b1 = b1 / a0;
//    filter->b2 = b2 / a0;
//    filter->a1 = a1 / a0;
//    filter->a2 = a2 / a0;
//
//    // Reset estados
//    filter->x1 = filter->x2 = 0.0f;
//    filter->y1 = filter->y2 = 0.0f;
//    filter->sample_rate = sample_rate;
//}

/**
 * @brief Aplica o filtro a uma nova amostra
 * @param filter: Ponteiro para estrutura do filtro
 * @param input: Nova amostra de entrada
 * @return Saída filtrada
 */
//bal_filter_type bandpass_filter_process(bandpass_filter_t *filter, bal_filter_type input) {
//    // Calcular saída
//	bal_filter_type output = filter->b0 * input +
//                   filter->b1 * filter->x1 +
//                   filter->b2 * filter->x2 -
//                   filter->a1 * filter->y1 -
//                   filter->a2 * filter->y2;
//
//    // Atualizar estados
//    filter->x2 = filter->x1;
//    filter->x1 = input;
//    filter->y2 = filter->y1;
//    filter->y1 = output;
//
//    return output;
//}
//
//void DEP_Reseta_filtro(bandpass_filter_t *filter){
//    filter->x1 = filter->x2 = 0.0f;
//    filter->y1 = filter->y2 = 0.0f;
//}
//

//***********************************************************************************************
//Modelo GEMINI

// Função para inicializar/reconfigurar o filtro passa-banda Butterworth de 2ª ordem
// fc_hz: Frequência central em Hz (frequência de rotação do rotor)
// bw_hz: Largura de banda em Hz (quão estreito/largo o filtro deve ser)
// fs_hz: Frequência de amostragem do ADC em Hz
// filter_instance: Ponteiro para a estrutura do filtro a ser configurada
//void initButterworthBandpass(bal_filter_type fc_hz, bal_filter_type bw_hz, bal_filter_type fs_hz, ButterworthBandpass_Filter_t* filter_instance) {
    // Parâmetros normalizados para o domínio analógico
//	bal_filter_type omega_c = 2.0f * M_PI * fc_hz; // Frequência angular central
//	bal_filter_type delta_omega = 2.0f * M_PI * bw_hz; // Largura de banda angular
//
//    // Fatores de pré-distorção para a Transformada Bilinear
//	bal_filter_type T = 1.0f / fs_hz; // Período de amostragem
//	bal_filter_type omega_low = (fc_hz - (bw_hz / 2.0f));
//	bal_filter_type omega_high = (fc_hz + (bw_hz / 2.0f));
//
//    // Proteção contra frequências negativas ou fora da faixa de Nyquist
//    if (omega_low <= 0 || omega_high >= (fs_hz / 2.0f)) {
//        // Tratar erro ou usar valores padrão
//        // Por simplicidade, vamos saturar ou avisar
//        if (omega_low <= 0) omega_low = 1.0f; // Ex: mínimo de 1Hz
//        if (omega_high >= (fs_hz / 2.0f)) omega_high = (fs_hz / 2.0f) - 1.0f; // Ex: máximo de Nyquist - 1Hz
//        if (omega_low >= omega_high) omega_low = omega_high - 2.0f; // Garante largura mínima
//    }
//
//    // Frequências de corte para o filtro passa-banda
//    bal_filter_type wc1 = tanf(M_PI * omega_low / fs_hz);
//    bal_filter_type wc2 = tanf(M_PI * omega_high / fs_hz);
//
//    // Coeficientes do filtro passa-banda (aproximação da transformação bilinear)
//    // Para um protótipo Butterworth de 2ª ordem, com ganho unitário no centro
//
//    // Coeficientes intermediários
//    bal_filter_type K = wc1 * wc2;
//    bal_filter_type alpha = sqrtf(K) / ((wc2 - wc1) / 2.0f); // Usamos Q-factor para ajustar a largura da banda
//    bal_filter_type Q_factor = fc_hz / bw_hz; // Q-factor do filtro
//    // Ajuste alpha para o Q-factor
//    alpha = 1.0f / Q_factor; // Para Butterworth, é sqrt(2) para 3dB, aqui ajustamos para a largura de banda
//
//    bal_filter_type C = 1.0f / tanf(M_PI * fc_hz / fs_hz); // Para o filtro passa-banda, centralizamos em fc
//    bal_filter_type D = 2.0f * cosf(2.0f * M_PI * fc_hz / fs_hz); // Fator de frequência central
//
//    bal_filter_type A = 1.0f + C * alpha; // Fator de ganho para normalização
//
//    // Coeficientes do Numerador (b) e Denominador (a)
//    // Coeficientes para um protótipo passa-banda de 2ª ordem
//    filter_instance->b[0] = (wc2 - wc1) / (1 + wc2 + wc1); // b0
//    filter_instance->b[1] = 0.0f;                        // b1
//    filter_instance->b[2] = -(wc2 - wc1) / (1 + wc2 + wc1); // b2
//
//    filter_instance->a[0] = 1.0f;                        // a0 (normalizado)
//    filter_instance->a[1] = -2.0f * (1 - K) / (1 + wc2 + wc1); // a1
//    filter_instance->a[2] = (1.0f - wc1 + wc2) / (1.0f + wc1 + wc2); // a2 // Isso é para filtro passa-baixa, precisa ser adaptado
//
//    // --- REVISÃO DOS COEFICIENTES PARA PASSA-BANDA PADRÃO ---
//    // A implementação de filtros IIR passa-banda pode ser complexa.
//    // Para simplificar e garantir que o ganho no centro seja ~1, vamos usar uma forma mais robusta.
//    // Usaremos a formulação do Cookbook de Robert Bristow-Johnson (ou similar)
//
//    bal_filter_type w0 = 2.0f * M_PI * fc_hz / fs_hz; // Frequência angular normalizada
//    bal_filter_type BW_rad = 2.0f * M_PI * bw_hz / fs_hz; // Largura de banda angular normalizada
//
//    bal_filter_type alpha_coeffs = sinf(w0) / (2.0f * Q_factor); // Q-factor (w0 / BW_rad)
//    bal_filter_type cos_w0 = cosf(w0);
//    bal_filter_type sin_w0 = sinf(w0);
//
//    bal_filter_type K_gain = sinf(BW_rad / 2.0f); // Ganho para Butterworth de 2a ordem, largura de banda
//
//    // Para um filtro passa-banda de 2ª ordem:
//    // b0 = sin(w0) / 2Q
//    // b1 = 0
//    // b2 = -sin(w0) / 2Q
//    // a0 = 1 + alpha
//    // a1 = -2*cos(w0)
//    // a2 = 1 - alpha
//
//    // Simplificando o cálculo dos coeficientes para a formulação direta de passa-banda
//    bal_filter_type Q = fc_hz / bw_hz; // Q-factor
//    if (Q == 0) Q = 0.707f; // Evitar divisão por zero, valor default para Butterworth
//
//    bal_filter_type K_butter = tanf(M_PI * bw_hz / fs_hz);
//    bal_filter_type K_w0 = cosf(2.0f * M_PI * fc_hz / fs_hz);
//
//    bal_filter_type alpha_filt = K_butter * K_butter + 1;
//
//    // Para um filtro passa-banda com Q-factor e w0
//    // Coeficientes de um filtro Biquad (Direta Forma II Transposta)
//    bal_filter_type q = 1.0f / (2.0f * Q); // Reciprocal de Q para calculos mais robustos
//    bal_filter_type K_param = tanf(M_PI * bw_hz / fs_hz); // K_param para a largura de banda
//    bal_filter_type om = 2.0f * M_PI * fc_hz / fs_hz;
//    bal_filter_type sn = sinf(om);
//    bal_filter_type cs = cosf(om);
//
//    bal_filter_type common_denom = 1.0f / (1.0f + q + K_param * K_param); // Normalization factor
//
//    filter_instance->b[0] = sn * q * common_denom;
//    filter_instance->b[1] = 0.0f; // B1 = 0 para passa-banda biquad
//    filter_instance->b[2] = -sn * q * common_denom;
//
//    filter_instance->a[0] = 1.0f; // Coeficiente a0 (normalizado para 1)
//    filter_instance->a[1] = (-2.0f * cs * (1.0f - K_param * K_param)) * common_denom;
//    filter_instance->a[2] = (1.0f - q + K_param * K_param) * common_denom;
//
//    // Resetar o histórico do filtro
//    filter_instance->xv[0] = filter_instance->xv[1] = filter_instance->xv[2] = 0.0f;
//    filter_instance->yv[0] = filter_instance->yv[1] = filter_instance->yv[2] = 0.0f;
//}

// Função para aplicar o filtro a uma nova amostra
//bal_filter_type applyFilter(bal_filter_type input_sample, ButterworthBandpass_Filter_t* filter_instance) {
//    // Shifta as amostras de entrada e saída
//    filter_instance->xv[2] = filter_instance->xv[1];
//    filter_instance->xv[1] = filter_instance->xv[0];
//    filter_instance->xv[0] = input_sample;
//
//    filter_instance->yv[2] = filter_instance->yv[1];
//    filter_instance->yv[1] = filter_instance->yv[0];
//
//    // Calcula a nova saída
//    filter_instance->yv[0] = (filter_instance->b[0] * filter_instance->xv[0]) +
//                             (filter_instance->b[1] * filter_instance->xv[1]) +
//                             (filter_instance->b[2] * filter_instance->xv[2]) -
//                             (filter_instance->a[1] * filter_instance->yv[1]) -
//                             (filter_instance->a[2] * filter_instance->yv[2]);
//
//    return filter_instance->yv[0];
//}
//
//void GEM_Reseta_filtro(ButterworthBandpass_Filter_t* filter_instance){
//    filter_instance->xv[0] = filter_instance->xv[1] = filter_instance->xv[2] = 0.0f;
//    filter_instance->yv[0] = filter_instance->yv[1] = filter_instance->yv[2] = 0.0f;
//}
//

//*****************************************************************************************


bal_filter_type filtro_iirCOD_MEU(adc_type inp){
	TFiltro *f = &Filtro;
	bal_filter_type finp = (bal_filter_type)inp;
	bal_filter_type fout = f->Coefs[0] * finp     + f->Coefs[1] * f->Delays[0] + f->Coefs[2] * f->Delays[1] - f->Coefs[3] * f->Delays[2] - f->Coefs[4] * f->Delays[3];
//  						  coefs(1) * dados(i) +    coefs(2) *    Delays(1) +    coefs(3) *    Delays(2) -    coefs(4) *    Delays(3) -    coefs(5) *    Delays(4);
	f->Delays[1] = f->Delays[0];
	f->Delays[0] = finp;
	f->Delays[3] = f->Delays[2];
	f->Delays[2] = fout;
	return fout;
}


void InitIIRFilterCOD_MEU(bal_filter_type v){
	bal_filter_type cf_PI = 3.14159265359f;
//	double cf_K = tan(cf_PI * Filtro64.FreqCentral / Filtro64.FreqSample);
//	bal_filter_type cf_K = tan(cf_PI * Bal.RPM.RPMFreq / Bal.FreqSample);
	bal_filter_type cf_K = tanf(cf_PI * v);
	bal_filter_type norm;
//	Filtro.Q = 2.5f;//0.7071f;
//	Filtro.Q = 0.7071f;

	norm = 1.0f / (1.0f + cf_K / Filtro.Q + cf_K * cf_K);
	Filtro.Coefs[0] = cf_K / (Filtro.Q * norm);
	Filtro.Coefs[1] = 0;
	Filtro.Coefs[2] = -Filtro.Coefs[0];
	Filtro.Coefs[3] = 2.0f * (cf_K * cf_K - 1.0f) * norm;
	Filtro.Coefs[4] = (1.0f - cf_K / Filtro.Q + cf_K * cf_K) * norm;


	for(int i = 0; i < 10; i++){
		Filtro.Delays[i] = 0;
	}
}

void MEU_Reseta_filtro(void){
	for(int i = 0; i < 10; i++){
		Filtro.Delays[i] = 0;
	}
}


//*****************************************************************************************

void Seta_Filtro_AI2(void){
}

void Seta_Filtro_AI(void){
//    Filtro.FreqCentral = Bal.RPM.RPMFreq;
//    Filtro.FreqSample = Bal.FreqSample;

//	if (Bal.TypeFilter == GEM){
//		initButterworthBandpass(Bal.RPM.RPMFreq, Filtro.Q, Bal.FreqSample, &filter_channel1);
//	}else
//	if (Bal.TypeFilter == DEP){
//		bandpass_filter_init(&vib_filter, Bal.RPM.RPMFreq, Filtro.Q, Bal.FreqSample);
//	}else
//	if (Bal.TypeFilter == MEU){
//		InitIIRFilterCOD_MEU(Bal.RPM.RPMFreq / Bal.FreqSample);
//	}else
	if (Bal.TypeFilter == GPT){
		biquad_bandpass_init(&filtro[0], Bal.FreqSample, Bal.RPM.RPMFreq, Filtro.Q);
		biquad_bandpass_init(&filtro[1], Bal.FreqSample, Bal.RPM.RPMFreq, Filtro.Q);
	}
}




bal_filter_type filtro_iir_ai(adc_type inp){
	if (Bal.TypeFilter == GPT){
		return biquad_process(&filtro[Bal.Canal], (bal_filter_type)inp);
	}
	return 0;
}

void reseta_filtro(void){
	if (Bal.TypeFilter == GPT){
		GPT_Reseta_filtro(&filtro[Bal.Canal]);
	}
}


void InitNotch60Hz(void){
	if(Bal.FiltroOn2 == 1){
		biquad_notch_init(&notch[0], Bal.FreqSample, 60.0f, 45.0f);	// filtro notch converncional
		biquad_notch_init(&notch[1], Bal.FreqSample, 60.0f, 45.0f);	// filtro notch converncional
	}
}

adc_type AplicaSubt60Hz(adc_type inp){
	return (adc_type)biquad_notch_process(&notch[Bal.Canal], (bal_filter_type)inp);
}

void InitPassaAlta(void){
//	hp1_init(&hp[0], Bal.FreqSample, 1.0f);
//	hp1_init(&hp[1], Bal.FreqSample, 1.0f);

	biquad_hp_init(&hp2[0], Bal.FreqSample, 2.0f, 2);	//, 0.707f);
	biquad_hp_init(&hp2[1], Bal.FreqSample, 2.0f, 2);	//, 0.707f);
}

adc_type AplicaPassaAlta(adc_type inp){
	return (adc_type) biquad_hp_process (&hp2[Bal.Canal], (bal_filter_type) inp);
//	return (adc_type)hp1_process(&hp[Bal.Canal], (bal_filter_type)inp);
}
