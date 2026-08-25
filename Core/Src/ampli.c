/*
 * ampli.c
 *
 *  Created on: Jan 2, 2025
 *      Author: fmaes
 */

#include "main.h"
#include "rhemabal.h"
#include "ampli.h"
#include "spi.h"
#include "mcp4261.h"
#include "pga11x.h"
#include "utils.h"
#include "string.h"
#include <stdlib.h>
#include "filtros.h"
#include "direct_mode.h"

extern char StrValores[MAX_STRS][MAX_STRS_LEN];
extern TFiltro Filtro;

extern SPI_HandleTypeDef hspi4;
#define SPI_AMPLI 		&hspi4

extern TIM_HandleTypeDef htim6;
//extern DAC_HandleTypeDef hdac1;

extern TBal Bal;
extern TAmpliCanal AmpliCanal[2];

extern OrderSmoothState smoothA;         // 1 estado por canal
extern OrderSmoothState smoothB;         // 1 estado por canal


uint8_t PGA_CHN[3] = {3, 2, 7};


void InitAmpli(void){
//	if(AmpliCanal[CANAL1].InputGain == 0){
//		AmpliCanal[CANAL1].InputGain = 2;
//	}
//	if(AmpliCanal[CANAL2].InputGain == 0){
//		AmpliCanal[CANAL2].InputGain = 2;
//	}
	SetInputGain(CANAL1, AmpliCanal[CANAL1].InputGain);
	SetInputGain(CANAL2, AmpliCanal[CANAL2].InputGain);

	PutPot(CANAL1, AmpliCanal[CANAL1].PotGain);
	PutPot(CANAL2, AmpliCanal[CANAL2].PotGain);

	PGA_ENB_ON;
	SetPGAGain(CANAL1, AmpliCanal[CANAL1].PGAGain);
	SetPGAGain(CANAL2, AmpliCanal[CANAL2].PGAGain);

	SetPGAGain(CANAL1, 0);
	Bal.Canal = CANAL1;
//	Filtro.Q = 0.7071;
//	Bal.RPM.RPMReferencia = 1800.0f;
//	Bal.RPM.Gradual = 4;
	Bal.Run = STOP_GET_WAVE;
	Bal.RPM.RPMVar = 5;
}

void SetPinGain(uint8_t c, uint8_t v){
	if(!c){
		A1B0_0;
		A1B1_0;
		A1B2_0;
		A1B3_0;
		if(v & 0x01){
			A1B0_1;
		}
		if(v & 0x02){
			A1B1_1;
		}
		if(v & 0x04){
			A1B2_1;
		}
		if(v & 0x08){
			A1B3_1;
		}
	}else{
		A2B0_0;
		A2B1_0;
		A2B2_0;
		A2B3_0;
		if(v & 0x01){
			A2B0_1;
		}
		if(v & 0x02){
			A2B1_1;
		}
		if(v & 0x04){
			A2B2_1;
		}
		if(v & 0x08){
			A2B3_1;
		}
	}
}

void ResetAmpliChargeOn(void){
	A1B0_1;
	A2B0_1;
}

void ResetAmpliChargeOff(void){
	A1B0_0;
	A2B0_0;
}

void ResetAmpliCharge(void){
//	uint32_t d = 100000;
	A1B0_1;
	A2B0_1;


//	BitTempo10ms = 0;
//	while(!BitTempo10ms);
	HAL_Delay(1000);

//	while(d--);
	A1B0_0;
	A2B0_0;

	SetPinGain(CANAL1, AmpliCanal[CANAL1].InputGain);
	SetPinGain(CANAL2, AmpliCanal[CANAL2].InputGain);
}


uint8_t GetPotGain(uint8_t c){
	return ValueToPercent(GetPot(c));
}


/*
 * Quando chamado, se o valor de g for 0, o comando deverá apenas selecionar o canal indicado por c.
 * Mas se a mudanca de canal for solicitada durante a analise de voltas, entao é agendada a mudanca
 * para quando a analise for finalizada
 */
void SetPGAGain(uint8_t c, uint8_t g){
	if(g){
		AmpliCanal[c].PGAGain = g;
		pga11x_select((uint8_t)PGA_CHN[c], g);
	}else{
//		pga11x_select((uint8_t)PGA_CHN[c], AmpliCanal[c].PGAGain);
//		Bal.Canal = c;

//		if(Bal.Run == STOP_GET_WAVE){ WAIT_NEXT_FASE
		if((Bal.Run == STOP_GET_WAVE) || (Bal.Run == WAIT_NEXT_FASE)){
			pga11x_select((uint8_t)PGA_CHN[c], AmpliCanal[c].PGAGain);
			Bal.Canal = c;
		}else{
			Bal.MudaCanal = CHANGE_CHANNEL;
			Bal.NovoCanal = c;
		}
	}
}

void SetPot(uint8_t c, uint16_t v){
	AmpliCanal[c].PotGain = PercentToValue(v);
	PutPot(c, AmpliCanal[c].PotGain);
}

void SetInputGain(uint8_t c, uint8_t v){
	AmpliCanal[c].InputGain = v;
	SetPinGain(c, v);
}

//HAT0;4;55;1
void SetaAmpli(uint8_t c){
	SetInputGain(c, (uint8_t )atoi(StrValores[1]));
	SetPot(c, (uint8_t )atoi(StrValores[1]));
	SetPGAGain(c, (uint8_t )atoi(StrValores[1]));
}
//envia


//HAC;CANAL;VALOR
//HAC;0;1	o valor de 1 a 15 sendo os valores 1, 2, 4 e 8 ligam capacitores unicos, os outros valores fazem combinacoes
//HAP;1;35  o valor é enviado em porcetagem
//HAG;0;8	o valor devem ser 1, 2, 4, 8, 16, 32, 64, 128
//HAc;0		le qual capacitor está sendo usado
//HAp;1		lê o valor do potenciometro do canal
//HAg;0		le o ganho usado no canal
//HAF;2.75
void ExecAmpli(uint8_t *S){
	uint8_t c;
	GetDados((char *)(S + 1), 2);
	c = (uint8_t)atoi(StrValores[0]);
	switch(*S){
			case 'S':	SetInputGain((uint8_t)c, atoi(StrValores[1]));
						if(c){
							OrderSmooth_Reset(&smoothB);
						}else{
							OrderSmooth_Reset(&smoothA);
						}
						if(DebugLevel){
							printf("Ok\r\n");
						}
						break;

			case 'A':	SetPot((uint8_t)c, atoi(StrValores[1]));
						if(DebugLevel){
							printf("Ok\r\n");
						}
						break;

			case 'C':	StrValores[1][0] = '0';
						StrValores[1][1] = 0;

			case 'G':   SetPGAGain((uint8_t)c, atoi(StrValores[1]));
						if(c){
							OrderSmooth_Reset(&smoothB);
						}else{
							OrderSmooth_Reset(&smoothA);
						}
						if(DebugLevel){
							printf("Ok\r\n");
						}
						break;

			case 'T':	SetaAmpli(c);
						break;

			case 'R':	ResetAmpliCharge();
						if(DebugLevel){
							printf("Reseta canais\r\n");
						}
						break;

			case 'F':	Filtro.Q = atof(StrValores[0]);		//HAF;0;2.75
						if(DebugLevel){
							printf("Ok\r\n");
						}
						break;

			case 'D':   AmpliCanal[c].CanalDir = atoi(StrValores[1]); // HAD0;1 ou HAD1;1
						break;

			case 'M':	Bal.QuantMedia[c] = atoi(StrValores[1]);	//HAM0;5
						break;

			case 'J':	Bal.TypeFilter = c;							//HAJ1
						break;

	}
}

