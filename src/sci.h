/**
 *    Name:         sci.h
 *    Description:  The serial port at its fastest, for the measuring discs to send their figures to the emulator.
 *    Version:      0.1.0
 *    Created:      23-12-2026
 *    Author:       Sebastian Toyos
 */
#pragma once

#include <janus.h>

#define SCI_BRR_FAST		0

static inline void
sci_fast(void)
{
	const cpu_sci_cfg_t cfg = {
		.mode = CPU_SCI_MODE_ASYNC,
		.length = CPU_SCI_LENGTH_8_BITS,
		.parity = CPU_SCI_PARITY_OFF,
		.parity_mode = CPU_SCI_PARITY_EVEN,
		.stop_bit = CPU_SCI_1_STOP_BIT,
		.mp = CPU_SCI_MP_OFF,
		.clock_div = CPU_SCI_CLOCK_DIV_4,
		.sck_config = CPU_SCI_SCK_DONTCARE,
		.baudrate = SCI_BRR_FAST
	};
	volatile cpu_ioregs_t * const regs = (volatile cpu_ioregs_t *)CPU_IOREG_BASE;

	cpu_sci_config_set(&cfg);
	regs->scr = 0x00;
	for (volatile uint32_t i = 0; i < 256; i++) {
	}
	regs->scr = 0x20;	/* TE */
}
