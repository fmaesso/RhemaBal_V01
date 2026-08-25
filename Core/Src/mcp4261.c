/*
 * mcp4261.c
 *
 *  Created on: Jan 2, 2025
 *      Author: fmaes
 */

#include "main.h"
#include "mcp4261.h"

const uint8_t PotPhy[2] = {1, 0};
uint8_t make_command_byte(int com, uint8_t address, uint16_t data){
	uint8_t _command_byte;
	if(data > 0xff && data <= 0x3FF){
			_command_byte = address << 4;                   // add address to _command_byte
			_command_byte = _command_byte | (data >> 8);    // add data to _command_byte
			_command_byte = _command_byte | (com << 2);     // add com to _command_byte
	}else{
			_command_byte = address << 4;                   // add address to _command_byte
			_command_byte = _command_byte | (com << 2);     // add com to _command_byte
	}

	return _command_byte;
}


//***********************************************************
//0123456     0123467
//TPR0        TPW1120  TPS
//**********************************************************
void PutPot(int c, uint16_t v){

	uint8_t p[2] = {make_command_byte(CB_WRITE, (uint8_t) PotPhy[c], v), (uint8_t )(v & 0xff)};
	POT_CS_ON;
	HAL_SPI_Transmit(&hspi4, p, 2, 1000);
	POT_CS_OFF;
//  vTaskDelay(5);
//  Channel.DigPot.ReadVal = MCP4262.analogRead(Channel.DigPot.Atualiza) & 0x01FF;
}

//
//uint8_t PotReg(void){
//	uint8_t t[2];
//	uint8_t r[2];
//	t[0] = 0x5C;
//	t[1] = 0;
//	POT_CS_ON;
//	HAL_SPI_TransmitReceive(&hspi4, t, r, 2, 1000);
//	POT_CS_OFF;
//
//}
//
uint16_t GetPot(uint8_t c){
	uint8_t t[2];
	uint8_t p[2] = {make_command_byte(CB_READ, (uint8_t) PotPhy[c], 0x00), 0x00};
	POT_CS_ON;
	HAL_SPI_Transmit(&hspi4, p, 1, 1000);
	HAL_SPI_Receive(&hspi4, t, 1, 1000);
	POT_CS_OFF;
	return ((p[0] << 8) | t[0]) & 0x01ff;
}
