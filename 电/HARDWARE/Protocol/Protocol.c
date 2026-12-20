#include "Protocol.h"

/* Decoder state machine: 0=wait AA 1=wait 55 2=recv CH 3=recv VAL 4=recv XOR */
static u8 s_state = 0;
static u8 s_ch = 0;
static u8 s_val = 0;

static Protocol_Frame_t s_frame = {0, 0, 0};

/*
 * Feed one byte into the decoder state machine. Called from USART1_IRQHandler
 * for every received byte. The ISR only stores the byte and sets a flag;
 * no time-consuming work is done here.
 */
void Protocol_RxByte(u8 byte)
{
	switch (s_state)
	{
		case 0:  /* wait for header byte 1 */
			if (byte == PROTO_HEAD1) s_state = 1;
			break;

		case 1:  /* wait for header byte 2 */
			if (byte == PROTO_HEAD2) s_state = 2;
			else if (byte == PROTO_HEAD1) s_state = 1;  /* AA again, keep waiting for 55 */
			else s_state = 0;                           /* bad header, resync */
			break;

		case 2:  /* receive channel number */
			s_ch = byte;
			s_state = 3;
			break;

		case 3:  /* receive value */
			s_val = byte;
			s_state = 4;
			break;

		case 4:  /* receive checksum byte and verify */
			if (byte == (PROTO_HEAD1 ^ PROTO_HEAD2 ^ s_ch ^ s_val))
			{
				s_frame.ch = s_ch;
				s_frame.val = s_val;
				s_frame.valid = 1;   /* checksum OK, mark one valid frame */
			}
			s_state = 0;             /* always return to start state */
			break;

		default:
			s_state = 0;
			break;
	}
}

/*
 * Fetch a frame in the main loop: if the valid flag is set, copy ch/val out
 * and clear the flag, returning 1. "Fetch-and-clear" avoids executing the
 * same decoded frame twice.
 */
u8 Protocol_GetFrame(u8 *ch, u8 *val)
{
	if (s_frame.valid)
	{
		*ch = s_frame.ch;
		*val = s_frame.val;
		s_frame.valid = 0;
		return 1;
	}
	return 0;
}
