/*
 * hampel.h
 *
 *  Created on: Oct 17, 2025
 *      Author: ferna
 */

#ifndef INC_HAMPEL_H_
#define INC_HAMPEL_H_


void bal_hampel_init(uint16_t w_phase, uint16_t w_amp,
                     float k_phase, float k_amp,
                     float alpha_phase, float alpha_amp);

void bal_hampel_update_ampli(uint8_t Canal, int ampli);
void bal_hampel_update_fase(uint8_t Canal, float fase_rad);

void bal_hampel_get(float *phaseA_f, float *phaseB_f, int16_t *ampA_f, int16_t *ampB_f);


#endif /* INC_HAMPEL_H_ */
