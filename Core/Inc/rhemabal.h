/*
 * rhemabal.h
 *
 *  Created on: Dec 21, 2024
 *      Author: fmaes
 */

#ifndef INC_RHEMABAL_H_
#define INC_RHEMABAL_H_

#include "main.h"

#define BKPSRAM_SIZE 4096
#define BKPSRAM_BASE_ADDR ((uint32_t*)0x38800000)  // Endereço base da Backup RAM
#define BKPSRAM_BASE	BKPSRAM_BASE_ADDR

enum{
	SPI_SPEED_2 = 0,
	SPI_SPEED_4,
	SPI_SPEED_8,
	SPI_SPEED_16,
	SPI_SPEED_32,
	SPI_SPEED_64,
	SPI_SPEED_128,
	SPI_SPEED_256
};

#define SPI_SPEED_POT	SPI_SPEED_128
#define SPI_SPEED_MEM	SPI_SPEED_8

#define SPI_SPD

typedef struct{
	uint32_t Speed;
	uint8_t Tipo;
}TSPI_Speed;

extern TSPI_Speed SPI_Speed;

typedef struct{
	uint8_t Run;
	uint8_t TypeNoise;
	uint8_t WaveType;
	float Freq;
	float StartAngle;
	float Voltage;
	float VOffset;
	float VNoise;
	uint32_t Amplitude;
	uint32_t NoiseFreq;
	uint32_t NoiseAmpli;
	uint32_t Offset;
	uint32_t QSamples;
	uint32_t Samples[600];
}TSigCal;

extern TSigCal SigCal;

#define VREF_EXT		3.0f
#define VCONST			VREF_EXT / 0xFFFF
#define MV_PER_NEWTON	235.7f
#define pC_N			330			//picoColumbs / Newton

#define nCap1			1.0f
#define nCap2			1.0f
#define nCap3			1.0f
#define nCap4			1.0f

#define CAP01			0.000000022f
#define CAP02			0.000000047f
#define CAP03			0.000000100f
#define CAP04			0.000000330f

#define MINForca		10.0f


#define LED_AZUL		0		//Led Azul
#define LED_AMARELO		1		//Led Amarelo
#define LED_VERMELHO	2		//Led Vermelho
#define PINO_PASE		3		//simulador de sensor de fase

#define LED_OFF		0
#define LED_ON		1
#define LED_PISCA	2
#define LED_COMPL	3
#define NO_LED		4

#define DESLIGA_USB		0
#define LIGA_USB		1

typedef struct{
	bool Status;
	uint32_t TimerOn;
	uint32_t TimerOff;
	uint32_t TempoOn;
	uint32_t TempoOff;
    GPIO_TypeDef *LedPort; // Porta GPIO (e.g., GPIOA, GPIOB)
    uint16_t LedPin;       // Pino GPIO (e.g., GPIO_PIN_0, GPIO_PIN_1)
	char Tipo;
	int QuantPisca;
}TLed;

extern TLed Led[4];


#define CANAL1		0
#define CANAL2		1


#define GEM			3
#define DEP			2
#define GPT			1
#define MEU			0


#define DIRECT_MODE


//extern TRPM RPM;

typedef struct{
	bal_filter_type	FreqCentral;
	bal_filter_type	Q;
	bal_filter_type	FreqSample;
	bal_filter_type	Coefs[10];
	bal_filter_type	Delays[10];
}TFiltro;

typedef struct{
	uint32_t SampleInitPos[2][15];			//quantidade de dados adquiridos
	float SampleRPMPos[2][15];				//quantidade de dados adquiridos
	uint8_t IndexAmostras[2];				//indexador dos ponterios de quantidade e rpm por volta
	adc_type MaxAmpli[2][15];
	adc_type MinAmpli[2][15];
	int PosMaxAmpli[2][15];
	int PosMinAmpli[2][15];
	float Fases[2][15];
	float MovFases[2][15];
}TBalanço;

extern TBalanço Balanço;

typedef struct{
	uint8_t InputGain;
	uint16_t PotGain;
	uint16_t PGAGain;
	uint8_t CanalDir;
}TAmpliCanal;

extern TAmpliCanal AmpliCanal[2];

typedef struct{
	float Angulo;
	float Amplitude;
}TCanalResult;

typedef struct{
	volatile uint32_t TimerSendBalanco;
	volatile uint32_t TimerSendBalancoCpy;
	uint8_t TimerSendBalancoBit;
}TTimers;

typedef struct{
	uint8_t Erro;
	uint8_t ErroRPM;
}TErro;

typedef struct{
	float RPMReferencia;	//rpm para se analizar o balanceamento enviado pelo sofware
	volatile uint16_t RPMAnterior;		//Divisor do timer da rpm
	volatile uint32_t RPMAtual;		//contador ligado pino fase
	float RPMFreq;		//contador ligado pino fase
	float RPMCalc;		//valor calaculado sobre o RPMCount
	float RPMVar;	//variacao maxima da rpm
	uint8_t WaitRPM;
	uint32_t ContadorRPM;
	uint32_t ContadorVoltas;
	uint8_t Estavel;
	uint8_t RPM_OK;
	uint8_t ErroRPM;
	uint32_t dif, t1, t2, t3, t4;
}TRPM;


typedef struct{
	adc_type *DataCanal;				//ponteiro dos dados
	float FreqSample;					//frequencia de amostragem do adc
	uint32_t QuantSample;				//quantidade de dados a ser coletado e enviado. Usado para analise ap
	uint8_t QuantVoltas;				//quantas voltas serão analisadas max de 4 voltas
	uint8_t QuantPorGrau;				//quantas amostras por grau serão analisadas
	volatile uint8_t FaseVoltas;		//controlador da volta em uso
	volatile uint32_t GetSamples;		//quantidade de dados adquiridos

	uint8_t Canal;
	uint8_t MudaCanal;
	uint8_t NovoCanal;
	TRPM	RPM;
	uint8_t StopBal;
	uint8_t DataBalOK;
	uint8_t DataTesteOK;
	uint32_t TempoSend;
	uint32_t ContadorEventos;
	uint32_t ContadorEventosCpy;
	uint8_t FiltroOn;
	uint8_t FiltroOn2;
	float FaseMediaAnterior[2];

	float FaseValida[2];
	float FaseValidaB2[2];

	float AmpliValido[2];
	float AmpliValidoB2[2];

	float FaseValidaSmt[2];
	float AmpliValidoSmt[2];

	float Coerencia1[2];
	float Coerencia2[2];

	uint8_t MediaFaseContador[2];
	adc_type AmpliMediaAnterior[2];
	adc_type OutlierAnterior[2];

	float RPMMedia;
	int ContaMedia[2];
	int QuantMedia[2];
	uint8_t FaseDados;
	volatile uint8_t DataOK;
	volatile uint8_t Run;
	uint8_t Rodando;
	uint8_t RodandoModo;
	uint32_t TempoRodando;
	volatile uint8_t BalSend;
	char TypeFilter;
	int ADCSaturado[2];
	double CapAtivo[2];
	uint8_t SendReq;
}TBal;

extern TBal Bal;



void ExecCmd(uint8_t *S);
void TimerTask(void);
void ExecFiles(uint8_t *S);
void InitBal(void);
void PiscaComm(void);
void PiscaCommVermelho(void);

#endif /* INC_RHEMABAL_H_ */
