/*
 * RF_Handling.h
 *
 *  Created on: 28.11.2017
 *      Author:
 */

#ifndef PORTISCH_H_
#define PORTISCH_H_

#include <stdbool.h>
#include <stdint.h>

#include "portisch_config.h"

// FIXME: not able to follow the math here
// e.g., 101 is not divisible by 4, 11, 4+11, nor 4*11
// 112 byte == 896 bits, so a RF signal with maximum of 896 bits is possible
// for bucket transmission, this depends on the number of buckets.
// E.g. 4 buckets have a total overhead of 11, allowing 101 bits (high/low pairs)
//#if INCLUDE_BUCKET_SNIFFING == 1
//    #define RF_DATA_BUFFERSIZE		112
//#else
//    #define RF_DATA_BUFFERSIZE		64
//#endif

// we share the radio buffer with the uart packets
// so even if sniffing is disabled, we still need buffer space
#if defined(BUCKET_SNIFFING_INCLUDED)
    // FIXME: calculate how many bytes we really need
    // FIXME: this is as many as we can squeeze out for now
    #define RF_DATA_BUFFERSIZE 112
	#define RF_MASK (RF_DATA_BUFFERSIZE - 1)
    // on the EFM8BB52 dev kit we have lots of RAM
    //#define RF_DATA_BUFFERSIZE 160
#else
    #define RF_DATA_BUFFERSIZE 64
	#define RF_MASK (RF_DATA_BUFFERSIZE - 1)
#endif

typedef enum
{
	RF_IDLE,
	RF_IN_SYNC,
	RF_BUCKET_REPEAT,
	RF_BUCKET_IN_SYNC,
	RF_DECODE_BUCKET,
	RF_FINISHED
} rf_state_t;

typedef enum
{
	STANDARD,
	ADVANCED
} rf_sniffing_mode_t;

// this bit basically acts as a flag to indicate a successful decoding when set
// the remainder of the bits can indicate which protocol id was decoded
#define RF_DATA_RECEIVED_MASK	0x80

extern __xdata rf_state_t rf_state;

extern __xdata uint8_t RF_DATA[RF_DATA_BUFFERSIZE];
// RF_DATA_STATUS
// Bit 7:	1 Data received, 0 nothing received
// Bit 6-0:	Protocol identifier
extern __xdata uint8_t RF_DATA_STATUS;
extern __xdata rf_sniffing_mode_t sniffing_mode;

extern __xdata uint16_t SYNC_LOW;
extern __xdata uint16_t BIT_HIGH;
extern __xdata uint16_t BIT_LOW;

extern __xdata uint8_t actual_byte;

extern __xdata uint16_t buckets[7];

// bucket sniffing
extern __xdata uint16_t bucket_sync;
extern __xdata uint8_t bucket_count;


extern bool buffer_out(uint16_t* bucket);
extern void HandleRFBucket(const uint16_t duration, const bool high_low);
extern void PCA0_DoSniffing(void);
extern void PCA0_StopSniffing(void);
extern void SendRFBuckets(uint16_t* buckets, uint8_t* rfdata, uint8_t data_len);
extern void SendBuckets(uint16_t *pulses,uint8_t* start, uint8_t start_size,uint8_t* bit0, uint8_t bit0_size,uint8_t* bit1, uint8_t bit1_size,uint8_t* end, uint8_t end_size,uint8_t bit_count,uint8_t* rfdata);
extern void SendBucketsByIndex(uint8_t index, uint8_t* rfdata);
extern void Bucket_Received(const uint16_t duration, const bool high_low);

void capture_handler(uint16_t current_capture_value);

#endif // PORTISCH_H_
