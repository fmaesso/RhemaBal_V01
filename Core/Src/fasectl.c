/*
 * fasectl.c
 *
 *  Created on: Jan 2, 2025
 *      Author: fmaes
 */

#include "main.h"
#include "rhemabal.h"
#include "utils.h"
#include "leds.h"
#include "fasectl.h"
#include "ampli.h"
#include "filtros.h"
#include "balance.h"
#include "filtro_iir.h"
#include "direct_mode.h"

extern TBal Bal;
//extern TBalanco Balanco;
extern TBalanço Balanco;
extern TTimers Timers;

extern adc_type ADCBuffer[MAX_ADC_BUFFER];
extern ADC_HandleTypeDef hadc1;
extern TErro Erro;

extern OrderSmoothState smoothA;         // 1 estado por canal
extern OrderSmoothState smoothB;         // 1 estado por canal


volatile uint8_t rpm_block = 0;


void CalcRPM(void){
	static uint32_t conta_rpm;//, conta_zero;
	rpm_block = 0;
	Bal.RPM.t1 = Bal.RPM.RPMAnterior;
	Bal.RPM.t2 = Bal.RPM.RPMAtual;
	rpm_block = 1;
	if(!Bal.RPM.t1){
		conta_rpm++;
		if(conta_rpm >= 2){
			TIM3->CNT = 0;
		}
	}else{
		conta_rpm = 0;
	}
	if(Bal.RPM.t2 & Bal.RPM.t1){
		if(Bal.RPM.t2 > Bal.RPM.t1){
			Bal.RPM.dif = Bal.RPM.t2 - Bal.RPM.t1;
		}else{
			Bal.RPM.dif = (0xFFFF + Bal.RPM.t2) - Bal.RPM.t1;
		}
		if(!Bal.RPM.dif){
			Bal.RPM.dif = 1;
		}
		if((Bal.RPM.t1 != Bal.RPM.t3) && (Bal.RPM.t2 != Bal.RPM.t4)){
			Bal.RPM.RPMFreq = (float)(100000.0f / Bal.RPM.dif);
			Bal.RPM.RPMCalc = Bal.RPM.RPMFreq * 60.0f;
		}
		if(((Bal.RPM.t3 == 0) && (Bal.RPM.t4 == 0)) || ((Bal.RPM.t1 != Bal.RPM.t3) && (Bal.RPM.t2 != Bal.RPM.t4))){
			Bal.RPM.t3 = Bal.RPM.t1;
			Bal.RPM.t4 = Bal.RPM.t2;
		}else{
			Bal.RPM.ErroRPM++;
		}
	}
	if(Bal.RPM.ErroRPM > 3){
		TIM3->CNT = 0;
		if(Bal.Run >= RUN_GET_WAVE){
			Erro.ErroRPM = 1;
			Erro.Erro = 1;
			StartStopBal(0);
		}
		Bal.RPM.RPMFreq = 0;
		Bal.RPM.RPMCalc = 0;
		Bal.RPM.RPMAnterior = 0;
		Bal.RPM.ErroRPM = 0;
		Bal.RPMMedia = 0;
	}
	if(Bal.RPM.ContadorRPM != Bal.RPM.ContadorVoltas){
		Bal.RPM.ContadorVoltas = Bal.RPM.ContadorRPM;
		if((fabs(Bal.RPM.RPMReferencia - Bal.RPM.RPMCalc) > 8.0f) && (Bal.RPM.RPMReferencia))
		{
			TIM_ADC->CR1 &= ~TIM_CR1_CEN;		//desliga timer do adc
			Bal.GetSamples = 0;
			Bal.RPM.WaitRPM = 0;
			Bal.RPM.Estavel = 0;
			if(Bal.Run == RUN_GET_WAVE){
				Bal.Run = WAIT_RPM_STABLE;
				Bal.SendReq = 2;
				OrderSmooth_Reset(&smoothA);
				OrderSmooth_Reset(&smoothB);
			}
		}else{
			if(Bal.RPM.Estavel <= RPM_ESTAVEL){
				Bal.RPM.Estavel++;
			}else{
//				if((!Bal.RPM.WaitRPM) && (Bal.Run == 1)){
				if((!Bal.RPM.WaitRPM) && ((Bal.Run == RUN_GET_WAVE) || (Bal.Run == WAIT_RPM_STABLE))){
					Bal.RPM.WaitRPM = 5;
					if(Bal.Run == WAIT_RPM_STABLE){
						Bal.Run = RUN_GET_WAVE;
						Bal.SendReq = 0;
					}
				}
			}
			Bal.RPM.ErroRPM = 0;
		}
		Bal.RPM.RPMReferencia = Bal.RPM.RPMCalc;
	}		//0x8009e42
}

void FaseInterrupt(void){
	Bal.RPM.ContadorRPM++;
	if(rpm_block){
		Bal.RPM.RPMAnterior = Bal.RPM.RPMAtual;
		Bal.RPM.RPMAtual = TIM3->CNT;
	}
	if(Bal.Run == RUN_GET_WAVE){
		{
			if(Bal.RPM.WaitRPM == 5){
				Bal.GetSamples = 0;
				Bal.DataCanal = ADCBuffer;
				Bal.FreqSample = (uint32_t)((Bal.RPM.RPMReferencia / 60) * (Bal.QuantPorGrau * 360));// - (Bal.QuantPorGrau * Bal.QuantVoltas) ;
				CalculaPeriodo(TIM_ADC, Bal.FreqSample);
				SetFiltCOD();
				InitNotch60Hz();
				InitPassaAlta();
				Bal.RPM.WaitRPM = 2;
			}else
			if(Bal.RPM.WaitRPM == 3){
				Bal.RPM.WaitRPM--;
			}else
			if(Bal.RPM.WaitRPM == 2){
				Bal.RPM.WaitRPM--;
			}
			if(Bal.RPM.WaitRPM == 1){
				if(Bal.FaseVoltas == Bal.QuantVoltas){
					HAL_ADC_Start(&hadc1);
					TIM_ADC->CR1 |= TIM_CR1_CEN;
					Bal.FaseVoltas--;
					Balanco.IndexAmostras[Bal.Canal] = 0;
				}else{
					Balanco.SampleInitPos[Bal.Canal][Balanco.IndexAmostras[Bal.Canal]] = Bal.GetSamples;
					Balanco.SampleRPMPos[Bal.Canal][Balanco.IndexAmostras[Bal.Canal]] = Bal.RPM.RPMCalc;
					Balanco.IndexAmostras[Bal.Canal]++;
					if(Bal.FaseVoltas){
						Bal.FaseVoltas--;
					}else{
						TIM_ADC->CR1 &= ~TIM_CR1_CEN;
						HAL_ADC_Stop(&hadc1);
						if(Bal.DataBalOK == EXEC_BAL_FUNC){
							Bal.RPM.WaitRPM = 3;
							Bal.Run = WAVE_OK_TO_BALANCE;
						}else{
							Bal.RPM.WaitRPM = 0;
							Bal.Run = WAVE_OK_TO_SEND;
						}
					}
				}
			}
		}
	}
	if(Bal.Rodando == 2){
		RunBalModo(Bal.TempoRodando);
	}
	Complementa_Led(LED_AZUL);
}

