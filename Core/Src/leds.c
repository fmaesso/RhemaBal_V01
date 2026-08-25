/*
 * leds.c
 *
 *  Created on: Jan 2, 2025
 *      Author: fmaes
 */

#include "main.h"
#include "rhemabal.h"
#include "utils.h"
#include "arquivos.h"
#include "leds.h"
#include <stdbool.h>

extern TLed Led[4];

void InitLed(void){
	Led[LED_AZUL].LedPort = LED_BLUE_GPIO_Port;
	Led[LED_AZUL].LedPin = LED_BLUE_Pin;
	Led[LED_AZUL].Tipo = NO_LED;
	Led[LED_AZUL].Status = false;
	Led[LED_AZUL].TimerOn = 500 / 10;
	Led[LED_AZUL].TimerOff = 500	/ 10;
	Led[LED_AZUL].TempoOn = 500 / 10;
	Led[LED_AZUL].TempoOff = 500	/ 10;
	Led[LED_AZUL].QuantPisca = 0;

	Led[LED_AMARELO].LedPort = LED_YELLOW_GPIO_Port;
	Led[LED_AMARELO].LedPin = LED_YELLOW_Pin;
	Led[LED_AMARELO].Tipo = NO_LED;
	Led[LED_AMARELO].Status = false;
	Led[LED_AMARELO].TimerOn = 500	/ 10;
	Led[LED_AMARELO].TimerOff = 500 / 10;
	Led[LED_AMARELO].TempoOn = 500	/ 10;
	Led[LED_AMARELO].TempoOff = 500 / 10;
	Led[LED_AMARELO].QuantPisca = 0;

	Led[LED_VERMELHO].LedPort = LED_RED_GPIO_Port;
	Led[LED_VERMELHO].LedPin = LED_RED_Pin;
	Led[LED_VERMELHO].Tipo = NO_LED;	//LED_PISCA;
	Led[LED_VERMELHO].TimerOn = 500	/ 10;
	Led[LED_VERMELHO].TimerOff = 500 / 10;
	Led[LED_VERMELHO].TempoOn = 500	/ 10;
	Led[LED_VERMELHO].TempoOff = 500 / 10;
	Led[LED_VERMELHO].Status = false;
	Led[LED_VERMELHO].QuantPisca = 0;


	Led[PINO_PASE].LedPort = FASE_SIM_GPIO_Port;
	Led[PINO_PASE].LedPin = FASE_SIM_Pin;
	Led[PINO_PASE].Tipo = NO_LED;
	Led[PINO_PASE].TimerOn = 500	/ 10;
	Led[PINO_PASE].TimerOff = 500 / 10;
	Led[PINO_PASE].TempoOn = 500	/ 10;
	Led[PINO_PASE].TempoOff = 500 / 10;
	Led[PINO_PASE].Status = false;
	Led[PINO_PASE].QuantPisca = 0;



	LedOff(LED_AZUL);
	LedOff(LED_AMARELO);
	LedOn(LED_VERMELHO);
	LedOn(PINO_PASE);
}

void LedOn(int l){
//	HAL_GPIO_WritePin(Led[l].LedPort, Led[l].LedPin, GPIO_PIN_RESET);
	Led[l].LedPort->ODR &= ~Led[l].LedPin;
	Led[l].Status = true;

}

void LedOff(int l){
//	HAL_GPIO_WritePin(Led[l].LedPort, Led[l].LedPin, GPIO_PIN_SET);
	Led[l].LedPort->ODR |= Led[l].LedPin;
	Led[l].Status = false;
}


void LedChange(int l){
	if(Led[l].Status){
		if(!Led[l].TimerOn--){
			Led[l].TimerOn = Led[l].TempoOn;
			LedOff(l);
			if(Led[l].QuantPisca){
				Led[l].QuantPisca--;
			}
		}
	}else{
		if(!Led[l].TimerOff--){
			Led[l].TimerOff = Led[l].TempoOff;
			LedOn(l);
			if(Led[l].QuantPisca){
				Led[l].QuantPisca--;
			}
		}
	}
}



//***********************************************************
//
//***********************************************************
void Complementa_Led(int l){

	if(Led[l].Status){
		LedOff(l);
	}else{
		LedOn(l);
	}
	Led[l].Tipo = NO_LED;
}



void ExecLed(void){
	for(int l = 0; l < 3; l++){
		switch(Led[l].Tipo){
			case LED_PISCA: LedChange(l);
							break;

			case LED_COMPL:	Complementa_Led(l);
							break;
		}
		if(Led[l].QuantPisca){
			LedChange(l);
		}
	}
}





