#ifndef __PROTOCOL_H
#define __PROTOCOL_H
#include "sys.h"

/*
 * Custom remote-control protocol (Task 1: protocol decoding)
 *
 * Frame format (5 bytes):  AA 55 | CH | VAL | XOR
 *   AA 55 : header (2 bytes, for synchronization)
 *   CH    : channel number. 0x01 = motor channel, 0x02 = servo channel
 *   VAL   : channel value. For CH=0x01: 0=stop 1=forward 2=back 3=left 4=right;
 *           for CH=0x02: angle (0~180)
 *   XOR   : checksum = AA ^ 55 ^ CH ^ VAL
 *
 * Decoding: the UART ISR feeds each byte to Protocol_RxByte; the state machine
 * recognizes the header, extracts channel and value, sets a valid flag on a
 * passing checksum, and the main loop fetches and executes the frame.
 */

#define PROTO_HEAD1   0xAA
#define PROTO_HEAD2   0x55
#define PROTO_CH_MOTOR  0x01
#define PROTO_CH_SERVO  0x02

typedef struct
{
	u8 ch;      /* channel number */
	u8 val;     /* value */
	u8 valid;   /* valid-frame flag: 1 means a new frame is ready to fetch */
} Protocol_Frame_t;

void Protocol_RxByte(u8 byte);           /* call once per received byte in UART ISR */
u8   Protocol_GetFrame(u8 *ch, u8 *val); /* fetch frame in main loop, 1 = got a valid frame */

#endif
