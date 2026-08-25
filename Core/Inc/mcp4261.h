/*
 * mcp4261.h
 *
 *  Created on: Jan 2, 2025
 *      Author: fmaes
 */

#ifndef INC_MCP4261_H_
#define INC_MCP4261_H_

#define TCON_ADDR       0x04       // Controls the state of each resistor network terminal connection.
#define STATUS_ADDR     0x05       // Status (STATUS) Register, This register contains 5 status bits. WiperLock bits, Shutdown bit, Write Protect bit, EEPROM write cycle.
#define VW0_ADDR        0x00       // Volatile Wiper 0
#define VW1_ADDR        0x01       // Volatile Wiper 1
#define NVW0_ADDR       0x02       // Non Volatile Wiper 0
#define NVW1_ADDR       0x03       // Non Volatile Wiper 1
#define CMD_WRITE_DATA  0x00

#define CB_WRITE        0x00       // Device commad bit for WRITE
#define CB_INCR         0x01       // Device commad bit for INCREMENT
#define CB_DECR         0x02       // Device commad bit for DECREMENT
#define CB_READ         0x03       // Device commad bit for READ

uint8_t PotReg(void);
void PutPot(int c, uint16_t v);
uint16_t GetPot(uint8_t c);

#endif /* INC_MCP4261_H_ */
