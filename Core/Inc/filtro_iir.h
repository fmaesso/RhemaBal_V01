/*
 * filtro_iir.h
 *
 *  Created on: Sep 22, 2025
 *      Author: ferna
 */

#ifndef INC_FILTRO_IIR_H_
#define INC_FILTRO_IIR_H_

#include "main.h"


bal_filter_type filtro_iir_ai(adc_type inp);
void Seta_Filtro_AI();
void reseta_filtro(void);

adc_type AplicaSubt60Hz(adc_type inp);
void InitNotch60Hz(void);


adc_type AplicaPassaAlta(adc_type inp);
void InitPassaAlta(void);

#endif /* INC_FILTRO_IIR_H_ */
