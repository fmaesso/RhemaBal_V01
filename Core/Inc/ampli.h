/*
 * ampli.h
 *
 *  Created on: Jan 2, 2025
 *      Author: fmaes
 */

#ifndef INC_AMPLI_H_
#define INC_AMPLI_H_

void ExecAmpli(uint8_t *S);
void InitAmpli(void);
void SetCanal(int c);
void ResetAmpliChargeOff(void);
void ResetAmpliChargeOn(void);
void ResetAmpliCharge(void);
void SetPinGain(uint8_t c, uint8_t v);
void SetInputGain(uint8_t c, uint8_t v);
void SetPotGain(uint8_t c);
void SetPGAGain(uint8_t c, uint8_t g);
uint8_t GetInputGain(uint8_t c);
uint8_t GetPotGain(uint8_t c);
uint8_t GetPGAGain(uint8_t c);
void InitCal(void);
void ExecCal(uint8_t *S);

#endif /* INC_AMPLI_H_ */
