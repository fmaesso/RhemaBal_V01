/*
 * balance.h
 *
 *  Created on: Jan 13, 2025
 *      Author: fmaes
 */

#ifndef INC_BALANCE_H_
#define INC_BALANCE_H_

#include "main.h"

void ExecBal(uint8_t *S);
void TIM5_Run(void);
void SendDataBal(void);
char StartStopBal(uint8_t c);
void RunBalanco(void);
//void SendBalDados(void);
void SendBalDados(uint8_t i);

void RunBalModo(int v);
#endif /* INC_BALANCE_H_ */
