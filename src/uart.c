/*
 *
 *  Created on: 02.16.2023
 *      Author: Jonathan Armstrong
 */

#include "project-defs.h"
#include "hal.h"

#if defined(UART_LOGGING_ENABLED)

    // for printf_tiny()
    #include <stdio.h>

#endif

#if defined(TARGET_MCU_OB38S003)
    // for access to SBUF definition
    #include "OB38S003.h"
    
#elif defined(TARGET_MCU_EFM8BB1) || defined(TARGET_MCU_EFM8BB1LCB)
    // these are just a difference in naming convention
    #define SBUF SBUF0
    #define SCON SCON0
#elif defined(TARGET_MCU_EFM8BB52)
    // this microcontroller does have two uarts
    #define SBUF SBUF0
    #define SCON SCON0
    #define TI SCON0_TI
    
    
    // supports printf_tiny() for uart logging/debugging output
    // eventually we might want to swap the uart assignments
    // because one is connected to the usb port at a fixed baud rate
    int putchar (int c)
    {
        uint8_t SFRPAGE_save = SFRPAGE;
        
        SFRPAGE = 0x20;
        
        // assumes UART is initialized (i.e., TI was set to 1)
        while (!SCON1_TI);
        SCON1_TI = 0;
        
        SBUF1 = c;
        
        // restore
        SFRPAGE = SFRPAGE_save;
        
        return c;
    }
#endif

#include "portisch_command_format.h"
#include "uart.h"

#include <stdint.h>


//
// the original implementation from RF-Bridge-EFM8BB1 looks similar to this implementation
// https://github.com/hrshygoodness/EFM32-Library/blob/master/v2/an/an0820_efm32_smart_card/usart_driver.c
//-----------------------------------------------------------------------------
// Global Variables
//-----------------------------------------------------------------------------
__xdata volatile uint8_t rxBuffer[RX_BUFFER_SIZE];
__xdata static volatile uint8_t rxHead = 0;
__xdata static volatile uint8_t rxTail = 0;


__xdata volatile uint8_t txBuffer[TX_BUFFER_SIZE];
__xdata static volatile uint8_t txHead = 0;
__xdata static volatile uint8_t txTail = 0;



__xdata static volatile uint8_t UART_Buffer_Write_Len = 0;

//__xdata static volatile uint8_t lastRxError;

// prefer to avoid storing in external ram to take advantage of bit addressable internal ram
static volatile bool gTXFinished = true;

//
static volatile uint8_t uartErrors = UART_ERR_NONE;

//-----------------------------------------------------------------------------
// UART ISR Callbacks
//-----------------------------------------------------------------------------
// removed to save code space

#if defined(UART_LOGGING_ENABLED)

// Returns current error flags and clears them atomically
uint8_t uart_get_errors(void)
{
    uint8_t err;
	
	// ES = 0
    disable_serial_interrupt();
	
    err = uartErrors;
    uartErrors = UART_ERR_NONE;
	
    //ES = 1;
	enable_serial_interrupt();
	
    return err;
}

#endif

void uart_write(const uint8_t value)
{
    SBUF = value;
}

// FIXME: this could probably be replaced with call to
// void init_serial_interrupt(void) which sets the same flag
void uart_init_tx_polling(void)
{
	TI = 1;
}

//=========================================================
//=========================================================
#if defined(TARGET_MCU_OB38S003)
void uart_isr(void) __interrupt (d_UART0_Vector)
#elif defined(TARGET_MCU_EFM8BB1) || defined(TARGET_MCU_EFM8BB1LCB)
void uart_isr(void) __interrupt (UART0_VECTOR)
#elif defined(TARGET_MCU_EFM8BB52)
void uart_isr(void) __interrupt (UART0_IRQn)
#endif
{
	uint8_t nextHead;
	uint8_t dataByte;
	
    // FIXME: not sure if it is a good idea to clear both flags together
    // FIXME: need to define bit mask if we want to clear sfr this way
    // buffer and clear flags immediately so we don't miss an interrupt while processing
    const uint8_t flags = SCON & (0x01 | 0x02);
	
	// clear flags
    SCON &= ~flags;
    
    // FIXME: this approach may be more portable because register address is not the same as a bit mask
    //const bool flagRI = RI;
    //const bool flagTI = TI;
    
    //RI = 0;
    //TI = 0;

    // receiving byte
    if (flags & 0x01)
    {
		nextHead = (rxHead + 1) & RX_MASK;
		
		// FIXME: use HAL instead?
		//if (!RB8)
		if (!(SCON & 0x04))
		{
			uartErrors |= UART_ERR_FRAME;
		}
		
        dataByte = SBUF;
		// RI = 0;

        // check if RI got set again immediately (indicates severe ISR latency)
		// if (RI)
        if (SCON & 0x01)
		{
            uartErrors |= UART_ERR_HW_OVERRUN;
        }

        // store byte if ring buffer has space
        if (nextHead != rxTail) {
            rxBuffer[rxHead] = dataByte;
            rxHead = nextHead;
        } else {
            // ring buffer full: set overflow flag and drop newest byte
            uartErrors |= UART_ERR_RX_OVF;
        }

    }

    // transmit byte
    if (flags & 0x02)
    {
        if (UART_Buffer_Write_Len > 0)
        {
            uart_write(txBuffer[txTail]);
            txTail++;
            UART_Buffer_Write_Len--;
            
            gTXFinished = false;
        } else {
            gTXFinished = true;
        }

        // handle wrap around
        if (txTail == TX_BUFFER_SIZE)
        {
            txTail = 0;
        }
    }
}


// we avoid the wait until finished loop of original portisch
// but can achieve the same behavior with calling functions
bool is_uart_tx_finished(void)
{
    return gTXFinished;
}

bool is_uart_tx_buffer_empty(void)
{    
    if ( UART_Buffer_Write_Len > 0 )
    {
        return false;
    }
    
    return true;
}


//************************************************************************
//Function: uart_getc()
//Purpose:  return byte from ringbuffer
//Returns:  lower byte:  received byte from ringbuffer
//          higher byte: last receive error
//************************************************************************
unsigned int uart_getc(void)
{
    unsigned int rxdata;

    if ( rxTail == rxHead )
    {
        // no data available
        return UART_NO_DATA;
    }

    // get data from receive buffer
    rxdata = rxBuffer[rxTail];
    rxTail++;

    // FIXME: we do this wrap around check before the array access in putc(), does it matter?
    if (rxTail == RX_BUFFER_SIZE)
    {
        rxTail = 0;
    }

    // FIXME: can not see where lastRxError is ever set?
    //rxdata |= (lastRxError << 8);
    //lastRxError = 0;
    
    return rxdata;
}

//************************************************************************
//Function: uart_putc()
//Purpose:  write byte to ringbuffer for transmitting via UART
//Input:    byte to be transmitted
//Returns:  none
//************************************************************************
void uart_putc(const uint8_t txdata)
{
    if (txHead == TX_BUFFER_SIZE)
    {
        txHead = 0;
    }

    txBuffer[txHead] = txdata;
    
    txHead++;
	
    UART_Buffer_Write_Len++;
    
#if defined(UART_LOGGING_ENABLED)

    if (UART_Buffer_Write_Len >= TX_BUFFER_SIZE)
    {
        printf_tiny("uart tx buffer overflow\r\n");
    }
    
#endif
    
}

void uart_put_command(const uint8_t command)
{
    // in other words 0xAA, sonoff convention maybe?
    uart_putc(RF_CODE_START);
    // defined here: https://github.com/Portisch/RF-Bridge-EFM8BB1/wiki/Commands
    uart_putc(command);
    // in other words 0x55
    uart_putc(RF_CODE_STOP);
}