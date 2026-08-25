/*
 * rhemabal.c
 *
 *  Created on: Dec 21, 2024
 *      Author: fmaes
 */

#include "main.h"
#include "rhemabal.h"
#include "utils.h"
#include "arquivos.h"
#include "leds.h"
#include <string.h>
#include <stdbool.h>
#include <stdio.h>
#include "memW25.h"
#include "Tmp75.h"
#include "ampli.h"
#include "ff.h"
#include "calibr.h"
#include "balance.h"
#include "fasectl.h"
#include "fault_log.h"
#include "nk700_hid.h"

#include "usb_otg.h"
#include "usb_device.h"
#include "usbd_cdc_acm_if.h"
#include "filtros.h"

char str[12];

extern DWORD fre_clust, fre_sect, tot_sect;
extern USBD_HandleTypeDef hUsbDevice;
extern uint8_t Buffer[4096];
extern uint8_t ReadFlashBuf[4096];
extern TTimers Timers;
extern TFiltro Filtro;
extern TErro Erro;
TBalanço Balanco;

extern AngularMovingAverage_t ama_state[];

extern volatile uint8_t BitTempo10ms, BitTempo100ms, BitTempo500ms, BitTempo1s, BitTempo2s, BitTempo5s, DivTimeLed, TempoPadraoLed;
//extern uint8_t WriteFlashBuf[4096];
extern TLed Led[4];

float LeTemp(void);




void InitBal(void){
	GetConfig();
//	MudaDirIntFase(INT_DIR_RISING);
	MudaDirIntFase(INT_DIR_FALLING);
	TIM3->CR1 |= TIM_CR1_CEN;
	InitLed();
	InitAmpli();
	InitCal();
	Bal.TypeFilter = GPT;
	Bal.FiltroOn2 = 1;
}

void ExecErro(void){
	if(Erro.Erro){
		Erro.Erro = 0;
		if(Erro.ErroRPM){
			Erro.ErroRPM = 0;
			Timers.TimerSendBalancoBit = 0;
			Timers.TimerSendBalancoCpy = 0;
			Timers.TimerSendBalanco = 0;
//			StartStopBal(0);
//			printf("Erro de RPM\r\n");
//			printf("SUSPENDED\r\n");
			if(Bal.Rodando == 1){
				Bal.Rodando = 2;
			}
		}
	}
}


//***********************************************************
//
//***********************************************************
void TimerTask(void){
	if(BitTempo10ms){
		CDC_TransmitStream_Supervisor(0);
		ExecLed();
		ExecErro();
		nk700_hid_task();		//Fase 2: no-op se g_usb_mode != USB_MODE_HID_NK700
		BitTempo10ms = 0;
	}
	if(BitTempo100ms){
		if(Bal.DataBalOK == EXEC_SEND_WAVE){	//envia os dados para montagem de grafico no app
			if(Bal.Run >= WAVE_OK_TO_SEND){
				Bal.Run++;
				SendDataBal();
			}
		}
		BitTempo100ms = 0;
	}
	if(BitTempo500ms){
		BitTempo500ms = 0;
	}
	if(BitTempo1s){
		CalcRPM();
		if (hUsbDevice.dev_state == USBD_STATE_CONFIGURED){
			LedOn(LED_AMARELO);
		}else{
			LedOff(LED_AMARELO);
		}
		BitTempo1s = 0;
	}
	if(BitTempo2s){
		BitTempo2s = 0;
	}
	if(BitTempo5s){
		BitTempo5s = 0;
	}
	if(Timers.TimerSendBalancoBit){
		Timers.TimerSendBalancoBit = 0;
		uint8_t v = EXEC_BAL_FUNC;
		if(Bal.StopBal){
			v = 0;
			Bal.StopBal = 0;
		}
		if(Bal.RodandoModo != 1){
			StartStopBal(v);
		}
	}
}             //0x800812d

void SendHelp(void){
	printf("Rhema Balanceadora V0.0 12/2024\r\n");
	printf("Filesystem OK:	%10lu KB, %10lu KB livres\r\n", tot_sect / 2, fre_sect / 2);
	printf("Temperatura da placa: %.4f\r\n", LeTemp());
	printf("Sensor RPM: OK\r\n");
	printf("Comandos:\r\n");
	printf("	**** USE o ';' como separador de argumentos ****\r\n");
	printf("F - Arquivos\r\n");
	printf("	R - Le arquivos - Ex.: FR/config.txt\r\n");
	printf("	W - Escreve arquivos - Ex.: FW/teste.txt;teste de escrita\r\n");
	printf("	L - Lista arquivos - Ex.: FL\r\n");
	printf("	D - Deleta arquivos - Ex.: FD/teste.txt\r\n");

	printf("H - Hardware\r\n");
	printf("	T - Le temperatura do sensor da placa\r\n");
	printf("	A - Configuracao do amplificador\r\n");
	printf("		S - Define qual cap será usado\r\n");
	printf("			Envia o canal e o valor\r\n");
	printf("			Ex.:HAS0;4 - Usa o cap 3 para o canal 0\r\n");

	printf("		A - Define a intensidade do amplificador para um canal\r\n");
	printf("			Envie o canal e a porcentagem do potencimetro\r\n");
	printf("			Ex.:HAP1;55 - Poe o pot. do canal 1 em 55%%\r\n");

	printf("		G - Define a intensidade do PGA para um canal\r\n");
	printf("			Envie o canal e o ganho entre 0 e 7\r\n");
	printf("			para os ganhos de 1, 2, 4, 8, 16, 32, 64 ou 128\r\n");
	printf("			Ex.:HAG1;3 - Poe o ganho do canal 1 com ganho de 8\r\n");
	printf("		C - Seleciona um dos canais\r\n");
	printf("			Ex.:HAC1\r\n");

//	printf("		s - Retorna qual cap está sendo usado. Ex.: HAc0\r\n");
//	printf("		p - Retorna valor do potencimentro do canal. Ex.: HAp0\r\n");
//	printf("		g - Retorna valor do PGA para um canal. Ex.: HAg0\r\n");

	printf("		T - Define em um unico comando os comandos C, P e G de um canal\r\n");
	printf("			Ex.: HAT0,4,55,3\r\n");
//	printf("		t - Retorna os valores do C, P e G dos dois canais\r\n");
//	printf("			Ex.:HAt retorna ao host 4,4,55,55,3,3\r\n");
//	printf("			sendo g, p e g dos canais 1 e 2\r\n");


	printf("	C - Configura os valores para calibragem.\r\n");
	printf("		S - Inicia e para a calibragem. Ex: HCS1\r\n");
	printf("		P - Configura os valores do Prescaler do timer gerador da frequencia, \r\n");
	printf("		    a amplitude do sinal e o offset\r\n");
	printf("			Ex.: HCP1200;1.0;1.0\r\n");
	printf("			Envia o prescaler, o tensao do sinal e o offset em volts\r\n");

	printf("	B - Configura e roda balanceamento.\r\n");
	printf("		S - Inicia o balanceamento. Ex: HBS100\r\n");
	printf("		P - Para a balanceamneto. Ex: HBP\r\n");

	printf("	S - Envia o status e os valores configurados nos amplificadores,\r\n");
	printf("		na calibragem e no balanceamento.Use HS\r\n");



}

void ExecFiles(uint8_t *S){
	GetDados((char *)(S + 1), 2);
	switch((char)*S){
		case 'M':	InitCard();
					break;

		case 'R':	//FR;/PASTA/NOME_ARQUIVO
//					ReadFile(StrValores[0], Buffer);
					ReadFile("/config.txt.txt", Buffer);
					printf((char *)Buffer);
					printf("\r\n");
					break;

		case 'W':	//W,/PASTA/NOME_ARQUIVO,data...
					WriteFile(StrValores[0], StrValores[1]);
					break;

		case 'L':	//L,/
					listDir();
					break;

		case 'D':   //D,1234
					DumpSD(atoi(StrValores[0]));
					break;

		case 'S': 	SetConfig();
					break;

		default:	if(DebugLevel){
						printf("Ok\r\n");
					}
		}
}

float LeTemp(void){
	float temp;
	One_ShotTemp();
	Read_TempCelsius(&temp);
	return temp;
}
/*
 *
CAP C1 = 0
AMP C1 = 1
GAIN C1 = 2
CAP C2 = 3
AMP C2 = 4
GAIN C2 = 5
SIM FREQ = 6
SIM AMPLI = 7
SIM OFFSET = 8
SIM RUN = 9
SIM NOISE FREQ = 10
SIM NOISE AMPLI = 11
SIM START ANGLE = 12
BAL RUN = 13
BAL REF RPM = 14
BAL Q VOLTAS = 15
BAL Q VOLTA GRAU = 16
TEMP BOARD = 17
 */
void GetStatus(uint8_t t){
	if (!t){
		printf("HS:,%d,%d,%d,%d,%d,%d,%.2f,%.2f,%.2f,%d,%lu,%.2f,%.1f,%d,%.2f,%d,%d,%d,%d,%.2f,%.2f\r\n",
									AmpliCanal[CANAL1].InputGain, AmpliCanal[CANAL2].InputGain,
									ValueToPercent(AmpliCanal[CANAL1].PotGain), ValueToPercent(AmpliCanal[CANAL2].PotGain),
									AmpliCanal[CANAL1].PGAGain, AmpliCanal[CANAL2].PGAGain,
									SigCal.Freq, SigCal.Voltage, SigCal.VOffset, SigCal.Run,
									SigCal.NoiseFreq, SigCal.VNoise, SigCal.StartAngle,
									Bal.DataBalOK, Bal.RPM.RPMReferencia,
									Bal.QuantVoltas, Bal.QuantPorGrau, Bal.QuantMedia[0], Bal.QuantMedia[1], Filtro.Q, LeTemp());
	}else{
		printf("Hs:%d,%d,%d,%d,%d,%d\r\n", AmpliCanal[CANAL1].InputGain, AmpliCanal[CANAL2].InputGain,
									 AmpliCanal[CANAL1].PGAGain, AmpliCanal[CANAL2].PGAGain,
									 Bal.QuantVoltas, Bal.QuantPorGrau);
	}
}



void ExecHardware(uint8_t *S){
//	GetDados((char *)S, 2);
	switch((char)*S){
		case 'A':	ExecAmpli((S + 1));
					break;

		case 'C':	ExecCal((S + 1));
					break;

		case 'B':	ExecBal((S + 1));
					break;

		case 'S':	GetStatus(0);		//HS
					break;

		case 's':	GetStatus(1);		//HS
					break;
	}
}

//  GravaMem(0);
//  LeMem(0);
void GetSerialNumber(void){
	uint32_t sn[3];
	sn[0] = HAL_GetUIDw0();
	sn[1] = HAL_GetUIDw1();
	sn[2] = HAL_GetUIDw2();
	printf("SN: %08X%08X%08X\r\n", sn[0], sn[1], sn[2]);
	sn[0] = HAL_GetDEVID();
	printf("ID: %08X\r\n", sn[0]);
	sn[0] = HAL_GetREVID();
	printf("RV: %08X\r\n", sn[1]);
	sn[0] = HAL_GetHalVersion();
	printf("HAL: %08X\r\n", sn[2]);

}


void ExecMem(uint8_t *S){
	GetDados((char *)(S + 1), 2);
	switch((char)*S){
		case 'W':	GravaMem(atoi(StrValores[0]));
					if(DebugLevel){
						printf("Escreveu\r\n");
					}
					break;

		case 'R':	LeMem(atoi(StrValores[0]));
					memory_dump(ReadFlashBuf, 4096);
					break;

		case 's':	printf("Status %02X\r\n", SPIF_ReadReg1(pW25Q));
					break;

		case 'w':	SPIF_WriteEnable(pW25Q);
					if(DebugLevel){
						printf("OK\r\n");
					}
					break;

		case 'e':	SPIF_EraseSector(pW25Q,atoi(StrValores[0]));
					if(DebugLevel){
						printf("OK\r\n");
					}
					break;

	}
}


void ExecNewFiles(uint8_t *S){
	switch((char)*S){
		case 'W':	NewWaveCal((S + 1));  //NW
					break;

//		case 'C':	NewCoefsFilt((S + 1));
//					break;
	}
}

void ExecErroHard(uint8_t *S){
	volatile uint32_t *p = (uint32_t*)0x00000001;
	int a, b = 0;
	switch((char)*S){
		case 'C':	FaultLog_Clear();

		case 'S':   FaultLog_Print();
					break;

		case 'T':	//*p = 0x1234;
//					a = 100;
//					int c = a/b;
//					printf("oK\r\n");
					break;
	}

}


void ExecCmd(uint8_t *S){
//	GetDados((char *)S, 2);
	switch((char)*S){
		case 'M': ExecMem((S + 1));		//Memoria
					break;

		case 'H': ExecHardware((S + 1));		//hardware
					break;

		case 'F': ExecFiles((S + 1));	//Files... Arquivos
					break;

		case '?': SendHelp();
					break;

		case 'E': ExecErroHard((S + 1));
					break;

		case 'V': printf("Ver.Firmware: 1.3.8 07/2026\n");
				  printf("Ver.Hardware: 0.0.1 01/2025\r\n");
				  GetSerialNumber();
				  break;

		case 'N': ExecNewFiles((S + 1));
					break;

		case 'r': NVIC_SystemReset();
					break;
	}
	//PiscaComm();
//	PiscaCommVermelho();
//	UsbCmd.Quant = 0;
	memset(&UsbCmd.Cmd[0], 0, sizeof(UsbCmd.Cmd));
}

void PiscaComm(void){
	Led[LED_AMARELO].QuantPisca = 7;
	Led[LED_AMARELO].TimerOn = 2;
	Led[LED_AMARELO].TimerOff = 2;
	Led[LED_AMARELO].TempoOn = 2;
	Led[LED_AMARELO].TempoOff = 2;
}

void PiscaCommVermelho(void){
	Led[LED_VERMELHO].QuantPisca = 3;
	Led[LED_VERMELHO].TimerOn = 2;
	Led[LED_VERMELHO].TimerOff = 2;
	Led[LED_VERMELHO].TempoOn = 2;
	Led[LED_VERMELHO].TempoOff = 2;
}
