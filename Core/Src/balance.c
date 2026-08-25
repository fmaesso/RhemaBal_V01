/*
 * balance.c
 *
 *  Created on: Jan 13, 2025
 *      Author: fmaes
 */
#include "main.h"
#include "balance.h"
#include "utils.h"
#include "rhemabal.h"
#include <string.h>
#include <stdlib.h>
#include "usbd_cdc_acm_if.h"
#include "nk700_hid.h"
#include "leds.h"
#include "arm_math.h"
#include "ampli.h"

#include "filtros.h"
#include "filtro_iir.h"
#include "direct_mode.h"

//#include "hampel.h"

extern float cosLUT[N_SAMPLES_PER_REV], sinLUT[N_SAMPLES_PER_REV];
extern OrderCtx orderCtx;
extern OrderSmoothState smoothA;         // 1 estado por canal
extern OrderSmoothState smoothB;         // 1 estado por canal

//extern Order1X_Context ctx;
//extern float cosLUT[N_SAMPLES_PER_REV];
//extern float sinLUT[N_SAMPLES_PER_REV];

extern char StrValores[MAX_STRS][MAX_STRS_LEN];
extern TBal Bal;
//extern TBalanco Balanco;
extern TBalanço Balanco;
extern TErro Erro;

extern ADC_HandleTypeDef hadc1;
extern TTimers Timers;

extern adc_type ADCBuffer[MAX_ADC_BUFFER];
extern adc_type TempADCBuffer[MAX_ADC_BUFFER];

extern uint8_t USB_Buffer[4096];

//extern IFX_PeakingFilter filt;
extern TFiltro Filtro;

extern AngularMovingAverage_t ama_state[2];


//bal_filter_type angle_buffer[4000];
void RetiraOffset(void);




void SendDataBal(void){
	adc_type maxv, minv;
	if(Bal.FiltroOn){
//		SetFiltCOD();
//		RetiraOffset();
		filtiirCOD(ADCBuffer, Bal.GetSamples);
	}
	FindMinMax(ADCBuffer, Bal.GetSamples, &minv, &maxv);
	if(Bal.Run == WAVE_SEND_PARAMS){
		printf("%d,%d,%d,%d,", Bal.Canal, AmpliCanal[Bal.Canal].InputGain, AmpliCanal[Bal.Canal].PotGain, AmpliCanal[Bal.Canal].PGAGain);
		printf("%hd,%hd,", minv, maxv);
		printf("%lu,%d,%d,%.2f,", Bal.GetSamples, Bal.QuantVoltas, Bal.QuantPorGrau, Bal.FreqSample);
		for(int i = 0; i < Bal.QuantVoltas - 1; i++){
			printf("%lu,", Balanco.SampleInitPos[Bal.Canal][i]);
		}
		printf("%lu,", Balanco.SampleInitPos[Bal.Canal][Bal.QuantVoltas - 1]);

		for(int i = 0; i < Bal.QuantVoltas - 1; i++){
			printf("%.2f,", Balanco.SampleRPMPos[Bal.Canal][i]);
		}
		printf("%.2f\r\n", Balanco.SampleRPMPos[Bal.Canal][Bal.QuantVoltas - 1]);
	}else
	if(Bal.Run == WAVE_SEND_DATA){
		uint32_t p = ((Bal.GetSamples * sizeof(adc_type)) / 512);
		p = (p + 1) * 512;
//		uint32_t p = (Bal.GetSamples * sizeof(adc_type));
		if(g_usb_mode == USB_MODE_CDC_MSC){		//em modo HID o CDC nao existe
			CDC_TransmitStream(0, (uint8_t *)ADCBuffer, p);
		}
		Bal.Run = STOP_GET_WAVE;
		Bal.FiltroOn = 0;
		Bal.DataBalOK = 0;
	}
}


//HBR1800
// A quantidade de dados é definida pela frequencia de leitura do adc.
//Ao se definir a RPM e a quantidade de dados por grau, defini-se a frequencia de amostragem
// (1800 / 60) * (8 * 360) =
void SetaRPM(void){
//	Bal.RPM.RPMReferencia = atof(StrValores[0]);
	Bal.QuantPorGrau = (uint8_t)atoi(StrValores[1]);
	if(Bal.QuantPorGrau > MAX_AMOSTRAS_GRAU){
		Bal.QuantPorGrau = MAX_AMOSTRAS_GRAU;
	}
	Bal.QuantVoltas = (uint8_t)atoi(StrValores[2]);
	if(Bal.QuantVoltas >= MAX_VOLTAS){
		Bal.QuantVoltas = MAX_VOLTAS;
	}
	if(((Bal.QuantPorGrau * 360) * Bal.QuantVoltas) > MAX_ADC_BUFFER){
		Bal.QuantVoltas = MAX_VOLTAS;
		Bal.QuantPorGrau = MAX_AMOSTRAS_GRAU;
	}
	Bal.FreqSample = (uint32_t)((Bal.RPM.RPMReferencia / 60) * (Bal.QuantPorGrau * 360));// - (Bal.QuantPorGrau * Bal.QuantVoltas) ;
	if(Bal.Run == RUN_GET_WAVE){
		CalculaPeriodo(TIM_ADC, Bal.FreqSample);
		SetFiltCOD();
	}
}

//HBr
//retorna a rpm lida
void GetRPM(void){
//	printf("RPM: %.2f Freq: %.2fHz - Var: %.2f\r\n", Bal.RPM.RPMCalc, Bal.RPM.RPMFreq, Bal.RPM.RPMVar);
	printf("HBMG:%.2f\r\n", Bal.RPM.RPMCalc);
//	printf("HBMG:%.2f\r\n", Bal.RPMMedia);
}

void RetiraOffset(void){
	int64_t media = 0;
	adc_type *buf = ADCBuffer;
	for(uint32_t i = 0; i < Bal.GetSamples; i++){
		media += *buf++;
	}
	media /= Bal.GetSamples;
	buf = ADCBuffer;
	for(uint32_t i = 0; i < Bal.GetSamples; i++){
		*buf++ -= (adc_type)media;
	}
}

#define MANUS

#ifdef DIRECT_MODE
void SendBalDados(uint8_t i){
//void SendBalDados(void){
	if(g_usb_mode == USB_MODE_HID_NK700){
		nk700_hid_on_bal_data(i);
		return;
	}
	char S[200], S1[30];
	memset((uint8_t *)S, 0, 200);
	memset((uint8_t *)S1, 0, 30);
	if(i == 1){
//			sprintf(S, "HBG:%ld,%.2f,%.2f,%d,%.2f,%d\r\n", Bal.ContadorEventos, Bal.RPMMedia, Bal.FaseValida[0], (adc_type)Bal.AmpliValido[0], Bal.FaseValida[1], (adc_type)Bal.AmpliValido[1]);
		sprintf(S, "HBG:%ld,%.2f,%.2f,%d,%.2f,%d\r\n", Bal.ContadorEventos, Bal.RPMMedia, Bal.FaseValidaSmt[0], (adc_type)Bal.AmpliValidoSmt[0], Bal.FaseValidaSmt[1], (adc_type)Bal.AmpliValidoSmt[1]);
		goto E1;
	}else
	if(Bal.MudaCanal == SWAP_CHANNEL){
//		if(i == 1){
////			sprintf(S, "HBG:%ld,%.2f,%.2f,%d,%.2f,%d\r\n", Bal.ContadorEventos, Bal.RPMMedia, Bal.FaseValida[0], (adc_type)Bal.AmpliValido[0], Bal.FaseValida[1], (adc_type)Bal.AmpliValido[1]);
//			sprintf(S, "HBG:%ld,%.2f,%.2f,%d,%.2f,%d\r\n", Bal.ContadorEventos, Bal.RPMMedia, Bal.FaseValidaSmt[0], (adc_type)Bal.AmpliValidoSmt[0], Bal.FaseValidaSmt[1], (adc_type)Bal.AmpliValidoSmt[1]);
//		}else
		{
			if(Bal.RodandoModo == 7){
				sprintf(S, "HBI:%.2f,%.2f,%d,%.2f,%d\r\n", Bal.RPMMedia, Bal.FaseValidaSmt[0], (adc_type)Bal.AmpliValidoSmt[0], Bal.FaseValidaSmt[1], (adc_type)Bal.AmpliValidoSmt[1]);
			}else{
				sprintf(S, "HBI:%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%d,%d,%d,%d", Bal.RPMMedia,
																							 Bal.FaseValida[CANAL1], Bal.AmpliValido[CANAL1],
																							 Bal.FaseValida[CANAL2], Bal.AmpliValido[CANAL2],
																							 Bal.FaseValidaB2[CANAL1], Bal.AmpliValidoB2[CANAL1],
																							 Bal.FaseValidaB2[CANAL2], Bal.AmpliValidoB2[CANAL2],
																							 Bal.FaseValidaSmt[CANAL1], Bal.AmpliValidoSmt[CANAL1],
																							 Bal.FaseValidaSmt[CANAL2], Bal.AmpliValidoSmt[CANAL2],
																							 Bal.Coerencia1[CANAL1], Bal.Coerencia1[CANAL2],
																							 Bal.Coerencia2[CANAL1], Bal.Coerencia2[CANAL2],
																							 AmpliCanal[CANAL1].InputGain, AmpliCanal[CANAL1].PGAGain,
																							 AmpliCanal[CANAL2].InputGain, AmpliCanal[CANAL2].PGAGain
																							 );
			}
//			sprintf(S, "HBI:%.2f,%.2f,%.2f,%.2f,%.2f\r\n", Bal.RPMMedia, Bal.FaseValida[0], Bal.AmpliValido[0], Bal.FaseValida[1], Bal.AmpliValido[1]);
		}
	}else{
//		sprintf(S, "HBI:%d,%.2f,%.2f,%.2f,%.2f,%.2f\r\n", Bal.Canal, Bal.RPMMedia, Bal.FaseValida[Bal.Canal], Bal.AmpliValido[Bal.Canal], Bal.MetI[Bal.Canal], Bal.Coerencia1[Bal.Canal], Bal.Coerencia2[Bal.Canal]);
//		sprintf(S, "HBI:%d,%.2f,%.2f,%.2f\r\n", Bal.Canal, Bal.RPMMedia, Bal.FaseValida[Bal.Canal], Bal.AmpliValido[Bal.Canal]);
//		printf("HBI:%d,%.2f,%.2f,%d\r\n", Bal.Canal, Bal.RPMMedia, Bal.FaseValida[Bal.Canal], (adc_type)Bal.AmpliValido[Bal.Canal]);

//		sprintf(S, "HBI:%d,%.2f,%.2f,%d\r\n", Bal.Canal, Bal.RPMMedia, Bal.FaseValida[Bal.Canal], (adc_type)Bal.AmpliValido[Bal.Canal]);

		sprintf(S, "HBI:%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%d,%d", Bal.RPMMedia,
																						 Bal.FaseValida[Bal.Canal], Bal.AmpliValido[Bal.Canal],
																						 Bal.FaseValidaB2[Bal.Canal], Bal.AmpliValidoB2[Bal.Canal],
																						 Bal.FaseValidaSmt[Bal.Canal], Bal.AmpliValidoSmt[Bal.Canal],
																						 Bal.Coerencia1[Bal.Canal], Bal.Coerencia2[Bal.Canal],
																						 AmpliCanal[Bal.Canal].InputGain, AmpliCanal[Bal.Canal].PGAGain
																						 );

	}
	if(S[0]){
		sprintf(S1,",%d\r\n", strlen(S));
		strcat(S, S1);
E1:
		memcpy(USB_Buffer, S, strlen(S));
		printf(S);
		PiscaComm();
	}
	if(Bal.FaseDados){
		for(int i = 0; i < Bal.QuantVoltas; i++){
			printf("%ld\r\n", Balanco.PosMaxAmpli[Bal.Canal][i] - Balanco.SampleInitPos[Bal.Canal][i]);
		}
		printf("\r\n");
		for(int i = 0; i < Bal.QuantVoltas; i++){
			printf("%d\r\n", Balanco.MaxAmpli[Bal.Canal][i]);
		}
		printf("\r\n");
	}
}
#else
void SendBalDados(uint8_t i){
//void SendBalDados(void){
	char S[100];
	memset((uint8_t *)S, 0, 100);
	if(Bal.MudaCanal == SWAP_CHANNEL){
		if((ama_state[0].current_count) && (ama_state[1].current_count)){
			if(i){
				sprintf(S, "HBG:%ld,%.2f,%.2f,%d,%.2f,%d\r\n", Bal.ContadorEventos, Bal.RPMMedia, Bal.FaseValida[0], (adc_type)Bal.AmpliValido[0], Bal.FaseValida[1], (adc_type)Bal.AmpliValido[1]);
			}else{
				sprintf(S, "HBI:%.2f,%.2f,%.2f,%.2f,%.2f\r\n", Bal.RPMMedia, Bal.FaseValida[0], Bal.AmpliValido[0], Bal.FaseValida[1], Bal.AmpliValido[1]);
//				printf("HBI:%.2f,%.2f,%d,%.2f,%d\r\n", Bal.RPMMedia, Bal.FaseValida[0], (adc_type)Bal.AmpliValido[0], Bal.FaseValida[1], (adc_type)Bal.AmpliValido[1]);
	//			printf("HBI:%.2f,%.2f,%d,%.2f,%d\r\n", Bal.RPMMedia, Bal.FaseValida[0], (adc_type)Bal.OutlierAnterior[0], Bal.FaseValida[1], (adc_type)Bal.OutlierAnterior[1]);
			}
		}
	}else{
		sprintf(S, "HBI:%d,%.2f,%.2f,%.2f\r\n", Bal.Canal, Bal.RPMMedia, Bal.FaseValida[Bal.Canal], Bal.AmpliValido[Bal.Canal]);
//		printf("HBI:%d,%.2f,%.2f,%d\r\n", Bal.Canal, Bal.RPMMedia, Bal.FaseValida[Bal.Canal], (adc_type)Bal.AmpliValido[Bal.Canal]);
	}
	if(S[0]){
		SendDataInChunks((uint8_t *)S, strlen(S));
		PiscaComm();
	}
	if(Bal.FaseDados){
		for(int i = 0; i < Bal.QuantVoltas; i++){
			printf("%ld\r\n", Balanco.PosMaxAmpli[Bal.Canal][i] - Balanco.SampleInitPos[Bal.Canal][i]);
		}
		printf("\r\n");
		for(int i = 0; i < Bal.QuantVoltas; i++){
			printf("%d\r\n", Balanco.MaxAmpli[Bal.Canal][i]);
		}
		printf("\r\n");
	}
}

#endif


void GetCap(void){
	uint8_t v = AmpliCanal[CANAL1].InputGain;
	Bal.CapAtivo[CANAL1] = 0.0f;
	if(v & 0x01){
		Bal.CapAtivo[CANAL1]+= CAP01;
	}
	if(v & 0x02){
		Bal.CapAtivo[CANAL1]+= CAP01;
	}
	if(v & 0x04){
		Bal.CapAtivo[CANAL1]+= CAP01;
	}
	if(v & 0x08){
		Bal.CapAtivo[CANAL1]+= CAP01;
	}

	v = AmpliCanal[CANAL2].InputGain;
	Bal.CapAtivo[CANAL2] = 0.0f;
	if(v & 0x01){
		Bal.CapAtivo[CANAL2]+= CAP01;
	}
	if(v & 0x02){
		Bal.CapAtivo[CANAL2]+= CAP01;
	}
	if(v & 0x04){
		Bal.CapAtivo[CANAL2]+= CAP01;
	}
	if(v & 0x08){
		Bal.CapAtivo[CANAL2]+= CAP01;
	}

}

void GetRange(void){
	if(Bal.RodandoModo >= 5){
		if(Bal.ADCSaturado[CANAL1]){
			if(AmpliCanal[CANAL1].InputGain <= 0x0e){
				AmpliCanal[CANAL1].InputGain++;
			}
			Bal.ADCSaturado[CANAL1] = 0;
		}
		if(Bal.ADCSaturado[CANAL2]){
			if(AmpliCanal[CANAL2].InputGain <= 0x0e){
				AmpliCanal[CANAL2].InputGain++;
			}
			Bal.ADCSaturado[CANAL2] = 0;
		}else
		if(Bal.RodandoModo == 5){
			if((Bal.Canal == CANAL1) && (Bal.AmpliValido[CANAL1] < MINForca)){
				if(AmpliCanal[CANAL1].InputGain >= 0x02){
					AmpliCanal[CANAL1].InputGain--;
				}
			}
			if((Bal.Canal == CANAL2) && (Bal.AmpliValido[CANAL2] < MINForca)){
				if(AmpliCanal[CANAL2].InputGain >= 0x02){
					AmpliCanal[CANAL2].InputGain--;
				}
			}
		}else
		if(Bal.RodandoModo == 6){
			if(Bal.AmpliValido[CANAL1] < MINForca){
				if(AmpliCanal[CANAL1].InputGain >= 0x02){
					AmpliCanal[CANAL1].InputGain--;
				}
			}
			if(Bal.AmpliValido[CANAL2] < MINForca){
				if(AmpliCanal[CANAL2].InputGain >= 0x02){
					AmpliCanal[CANAL2].InputGain--;
				}
			}
		}
		SetPinGain(CANAL1, AmpliCanal[CANAL1].InputGain);
		SetPinGain(CANAL2, AmpliCanal[CANAL2].InputGain);
		GetCap();
	}
}

#ifdef DIRECT_MODE

void RunBalanco(void){
	double media_rpm = 0.0f;
	float alpha = 0.20f;    // ajuste: 0.1 mais suave, 0.3 mais rápido
	float gate  = 0.60f;    // só suaviza quando coerência >= 0.80
	int hold    = 1;        // mantém último se coerência cair

//	Order1X_Result r = Order1X_ComputeAvg(&ctx, ADCBuffer, Bal.QuantVoltas, 2, 2);
	int p = Bal.QuantVoltas - 1;
	for(int i = 0; i < Bal.QuantVoltas - 1; i++){
		Balanco.SampleInitPos[Bal.Canal][p] = Balanco.SampleInitPos[Bal.Canal][p - 1];
		p--;
	}
	Balanco.SampleInitPos[Bal.Canal][0] = 0;

	OrderSummary r = Order_ComputeSummary_1x2x(&orderCtx,
			ADCBuffer,
			Balanco.SampleInitPos[Bal.Canal],
			Bal.QuantVoltas, 1, 2);

	Bal.FaseValida[Bal.Canal] = r.bin1.phase_deg;
	Bal.AmpliValido[Bal.Canal] = r.bin1.amp;
	Bal.Coerencia1[Bal.Canal] = r.bin1.coherence;
	Bal.FaseValidaB2[Bal.Canal] = r.bin2.phase_deg;
	Bal.AmpliValidoB2[Bal.Canal] = r.bin2.amp;
	Bal.Coerencia2[Bal.Canal] = r.bin2.coherence;

//	OrderSmoothOut ui = OrderSmooth_UpdateFromSummary(&smoothA, &r, alpha, gate, hold);

	if(!Bal.Canal){
		OrderSmoothOut ui = OrderSmooth_UpdateFromSummary(&smoothA, &r, alpha, gate, hold);
		Bal.FaseValidaSmt[CANAL1] = ui.PH1_smooth;
		Bal.AmpliValidoSmt[CANAL1] = ui.A1_smooth;
	}else{
		OrderSmoothOut ui = OrderSmooth_UpdateFromSummary(&smoothB, &r, alpha, gate, hold);
		Bal.FaseValidaSmt[CANAL2] = ui.PH1_smooth;
		Bal.AmpliValidoSmt[CANAL2] = ui.A1_smooth;
	}

	for(int i = 0; i < Bal.QuantVoltas; i++){
		media_rpm+= Balanco.SampleRPMPos[Bal.Canal][i];
	}
	media_rpm /= (double)(Bal.QuantVoltas);
	Bal.RPMMedia = media_rpm;

	if(Bal.DataBalOK == EXEC_BAL_FUNC){
		Timers.TimerSendBalancoCpy = Bal.TempoSend;
	}
}

#else

void RunBalanco(void){
	double media_rpm = 0.0f;
	int lm;
	int li;
	int lf;
	int lt;

	filtiirCOD(ADCBuffer, Bal.GetSamples);

	lm = Bal.QuantVoltas / 4;
	li = (Bal.QuantVoltas / 2) - lm;
	lf = (Bal.QuantVoltas / 2) + lm;
	lt = lf - li;
	FindPosMax();

	if(Bal.RodandoModo <= 3){
		GetAmpli(li, lf);
	}else{
		GetAmpliCarga(li, lf);
	}
	GetPhaseAmpli(li, lf);


//	GetAmpliHampel();
//	GetPhaseAmpliHampel();
//	bal_hampel_get(&Bal.FaseValida[0], &Bal.FaseValida[1], &Bal.OutlierAnterior[0], &Bal.OutlierAnterior[1]);

	for(uint32_t i = li; i < lf; i++){
		media_rpm+= Balanco.SampleRPMPos[Bal.Canal][i];
	}
	media_rpm /= (double)(lt);
	Bal.RPMMedia = media_rpm;
	if(Bal.DataBalOK == EXEC_BAL_FUNC){
		Timers.TimerSendBalancoCpy = Bal.TempoSend;
	}
}

#endif

//void TIM5_IRQHandler(void){
//Timer de captura do adc
void TIM5_Run(void){
	uint32_t v;
	v = HAL_ADC_GetValue(&hadc1);
	if(v > 65000){
		Bal.ADCSaturado[Bal.Canal]++;
	}

	if(AmpliCanal[Bal.Canal].CanalDir){
		v = 0xffff - v;
	}
	if(Bal.FiltroOn2){
		v = AplicaPassaAlta(v);
		v = AplicaSubt60Hz(v);
	}
//	if(Bal.FiltroOn){
//		*Bal.DataCanal++ = filtro_iirCOD(v);
//	}else{
		*Bal.DataCanal++ = v;
//	}
	if(Bal.GetSamples < MAX_ADC_BUFFER){
		Bal.GetSamples++;
	}else{
		Bal.GetSamples = 0;
	}
	HAL_ADC_Start(&hadc1);
}

/*
 * Se a variavel Bal.MudaCanal estiver com o valor 1, o canal será comutado para o canal indicado em Bal.NovoCanal
 * Se a analise de fase estiver ativa e o valor de MudaCal estiver em alternancia de canais, a funcao complementará
 * o valor de Bal.Canal e comutará para o outro canal
 */
void GerCanal(void){
	if(Bal.MudaCanal == CHANGE_CHANNEL){
		Bal.MudaCanal = NO_CHANGE_CHANNEL;
		SetPGAGain(Bal.NovoCanal, 0);
	}else
	if(Bal.DataBalOK == EXEC_BAL_FUNC){
		if(Bal.MudaCanal == SWAP_CHANNEL){
			uint8_t c = ~(Bal.Canal & 0x01) & 0x01;
			if(!c){
				Bal.ContadorEventos++;
			}
			if(DebugLevel){
				printf("Inverte para canal %d. Controle: ", c);
				printf("%ld\r\n", Bal.ContadorEventos);
			}
			SetPGAGain(c, 0);
		}
	}
}

//HBS0;0
char StartStopBal(uint8_t c){
	if(c >= 1){
		GerCanal();
//		if(Bal.RodandoModo >= 5){
//			if((ama_state[CANAL1].current_count == Bal.QuantMedia[CANAL1]) || (ama_state[CANAL2].current_count == Bal.QuantMedia[CANAL2])){
//				GetRange();
//			}
//		}
		Bal.RPM.ContadorRPM = 1;
		Bal.RPM.ContadorVoltas = 0;
		Bal.FaseVoltas = Bal.QuantVoltas;
		Bal.GetSamples = 0;
		Bal.DataCanal = ADCBuffer;
		Bal.DataBalOK = c;
		Bal.StopBal = 0;
#ifdef DIRECT_MODE
		Bal.QuantSample =  (360 * Bal.QuantPorGrau ) * Bal.QuantVoltas;
#endif
		if(c == EXEC_BAL_FUNC){
			Bal.FiltroOn = 1;
			if(Bal.RPM.WaitRPM == 6){
				Bal.RPM.WaitRPM = 5;
			}
		}
		if(Bal.Run != WAIT_RPM_STABLE){
			Bal.Run = RUN_GET_WAVE;
		}
		return 1;
	}else{
//		Order1X_Init(&ctx, N_SAMPLES_PER_REV, cosLUT, sinLUT);
//		OneX_Init(&ctx, N_SAMPLES_PER_REV, cosLUT, sinLUT);
		Order_Init(&orderCtx, N_SAMPLES_PER_REV, cosLUT, sinLUT);
//		init_angular_moving_average(&ama_state[0]);
//		init_angular_moving_average(&ama_state[1]);

		SetPinGain(CANAL1, AmpliCanal[CANAL1].InputGain);
		SetPinGain(CANAL2, AmpliCanal[CANAL2].InputGain);

		Bal.RPM.t3 = 0;
		Bal.RPM.t4 = 0;

		TIM_ADC->CR1 &= ~TIM_CR1_CEN;
		Bal.RPM.ContadorRPM = 0;
		Bal.RPM.ContadorVoltas = 0;
		Bal.ContaMedia[0] = 0;
		Bal.ContaMedia[1] = 0;
		Bal.RPM.WaitRPM = 0;
		Bal.RPM.Estavel = 0;
		Bal.DataBalOK = 0;
		Bal.FiltroOn = 0;
		Bal.Run = STOP_GET_WAVE;
		Bal.SendReq = 0;
		Bal.TempoSend = 0;
		Timers.TimerSendBalanco = 0;
		return 0;
	}
}


//HBA;10000;48000;20.0
void GetAmostras(void){
	Bal.DataCanal = ADCBuffer;
	Bal.QuantSample = atoi(StrValores[0]);
	uint32_t fs = (uint32_t) atoi(StrValores[1]);
//	Bal.RPM.RPMFreq =   atof(StrValores[2]);
	Bal.FreqSample = fs;
	CalculaPeriodo(TIM_ADC, fs);
	InitNotch60Hz();
//	SetFiltCOD();
//	InitFiltroPassaBaixa(45.0f / fs);
	memset((uint8_t *)&ADCBuffer, 0, MAX_ADC_BUFFER * sizeof(adc_type));
	Bal.DataTesteOK = 1;
	Bal.GetSamples = 0;
	HAL_ADC_Start(&hadc1);
	Bal.DataOK = 0;
	TIM_ADC->CR1 |= TIM_CR1_CEN;
	while(!Bal.DataOK){
		if(Bal.GetSamples >= Bal.QuantSample){
			TIM_ADC->CR1 &= ~TIM_CR1_CEN;
			break;
		}
	}
	uint32_t p = (Bal.GetSamples * sizeof(adc_type));
//	SendDataInChunks((uint8_t *)ADCBuffer, p);
	if(g_usb_mode == USB_MODE_CDC_MSC){		//em modo HID o CDC nao existe
		CDC_TransmitStream(0, (uint8_t *)ADCBuffer, p);
	}
	Bal.DataOK = 0;
	Bal.GetSamples = 0;
	Bal.DataTesteOK = 0;
}

//ajusta a frequencia do timer de interrupcao para leitura do adc
void SetFreq(void){
	TIM_ADC->CR1 &= ~TIM_CR1_CEN;
	CalculaPeriodo(TIM_ADC, atoi(StrValores[0]));
	TIM_ADC->CR1 |= TIM_CR1_CEN;
}

//HBRM20000
void MandaTeste(void){
	adc_type *p = ADCBuffer;
	int v = atoi(StrValores[0]);
	for(int i = 0; i < v; i++){
		*p++ = (short)i;
	}
//	CDC_Transmit(0, (uint8_t *)ADCBuffer, (v * sizeof(short)));
//	SendDataInChunks((uint8_t *)ADCBuffer, (v * sizeof(short)));
	if(g_usb_mode == USB_MODE_CDC_MSC){		//em modo HID o CDC nao existe
		CDC_TransmitStream(0, (uint8_t *)ADCBuffer, (v * sizeof(short)));
	}
}

//HBR
void ExecRPM(uint8_t *S){

	switch(*S){
			case 'S':	SetaRPM();		//HBRS1800;8;8
						break;

			case 'G':	GetRPM();		//HBMG
						break;

			case 'M':	MandaTeste();
						break;

			case 'I':	MudaDirIntFase( *(S + 1) & 0x01); //HBRI0 Muda a interrupcao de borda de subida para borda de descida
						break;


			};

}

void RunBalModo(int v){

	switch(Bal.RodandoModo){
		case 1:
				Bal.BalSend = WAIT_TO_SEND_DATA_BAL;//HBR Inicia a coleta, calculo mas nao envia os dados
				Bal.MudaCanal = SWAP_CHANNEL;		// faz com que leia os dois canais sequenciamente
				break;
		case 2:
		case 5:
				Bal.BalSend = SEND_DATA_BAL;
				Bal.MudaCanal = NO_CHANGE_CHANNEL;
				break;
		case 3:
		case 6:
		case 7:
				Bal.BalSend = SEND_DATA_BAL;
				Bal.MudaCanal = SWAP_CHANNEL;
				break;
	}
	if(v != 100){
		v = 100;
	}
	Bal.TempoSend = v;	//HBI;100 Roda a coleta, calculo e envia dos dados de balanceamento
	Timers.TimerSendBalancoCpy = Bal.TempoSend; // e roda a cada n ms
	Bal.TempoRodando = v;
	Bal.Rodando = 1;
}


void ExecBal(uint8_t *S){
//	uint8_t c;
	GetDados((char *)(S + 2), 2);
//	c = *(S + 1) & 0x01;	//(uint8_t)atoi(StrValores[0]);
	switch(*S){

			case 'N':	if(Bal.Rodando == 0){		//HBN
							printf("STOPED\r\n");
						}else
						if(Bal.Rodando == 1){
							printf("RUNNING\r\n");
						}else
						if(Bal.Rodando == 2){
							printf("SUSPENDED\r\n");
						}
						break;

			case 'M':	ExecRPM(S + 1);
						if(DebugLevel){
							printf("Ok\r\n");
						}
						break;

			case 'R':							//HBR;100 Modo Tectrol. Espera solicitacao de envio
						Bal.RodandoModo = 1;
						RunBalModo(100);
						break;

			case 'I':							//HBI;100 Modo canal selecionado
						Bal.RodandoModo = 2;
						RunBalModo(atoi(StrValores[0]));
						break;

			case 'T':							//HBT;100 Modo 2 canais manda direto
						Bal.RodandoModo = 3;
						RunBalModo(atoi(StrValores[0]));
						break;

			case 'i':							//Modo canal selecionado amplitude um Newtons
						Bal.RodandoModo = 5;
						RunBalModo(atoi(StrValores[0]));
						break;

			case 'W':
						Bal.RodandoModo = 7;		//envia 2 canais manda direto como o Tectrol
						RunBalModo(atoi(StrValores[0]));
						break;

			case 't':							//modo 2 canais manda direto amplitude um Newtons
						Bal.RodandoModo = 6;
						RunBalModo(atoi(StrValores[0]));
						break;

			case 'P':  	//Bal.StopBal = 1;						//Para os calculos de balanceamento e o envio
						Bal.Run = STOP_GET_WAVE;
						Bal.MudaCanal = NO_CHANGE_CHANNEL;
						Timers.TimerSendBalancoCpy = 0;
						Timers.TimerSendBalancoBit = 0;
						Timers.TimerSendBalanco = 0;
						StartStopBal(0);
						Bal.Rodando = 0;
						Bal.RodandoModo = 0;
						Bal.ContadorEventos = 0;
						if(DebugLevel){
							printf("Balanceamento inativo\r\n");
						}
						break;

			case 'F':	Bal.FiltroOn = 1;						//HBF1 solicita grafico com filtro ativo
			case 'S':	if(StartStopBal(*(S + 1) & 0x01)){		//HBS1 solicita grafico sem o filtro
							Bal.ContaMedia[0] = 0;
							Bal.ContaMedia[1] = 0;
						}
						break;

			case 'A':	GetAmostras();
						break;

			case 'C':	Bal.MudaCanal = *(S + 1) & 0x03;//HBC2
						if(DebugLevel){
							printf("Ok\r\n");
						}
						break;

			case 'D':	if(Bal.FaseDados){
							Bal.FaseDados = 0;		//HBD
						}else{
							Bal.FaseDados = 1;		//HBD
						}
						break;

			case 'G':	//SendBalDados(SEND_DATA_BAL);
						if(Bal.SendReq == 0){
							if((Bal.Rodando) && (Bal.RPM.Estavel == 3)){
								StartStopBal(EXEC_BAL_FUNC);
								Bal.SendReq = 1;
							}else{
								SendBalDados(1);
							}
						}else
						if(Bal.SendReq == 2){
							SendBalDados(1);
						}

						break;
//						MudaDirIntFase(*(S + 1) & 0x01);		//HBC1 ou HBC0 muda a interrupcao do sensor de fase para cima ou baixo


//			case 'F':	SetFreq(); //HBF
//						break;

	}
}


