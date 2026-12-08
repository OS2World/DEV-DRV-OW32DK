/*
 * ow32timer.h - OW32DK: the periodic timer of kit\timer.asm (16-bit part).  See timer.asm for the rules.
 * Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
 */
#ifndef OW32TIMER_H_INCLUDED
#define OW32TIMER_H_INCLUDED

/* Call core_interrupt(op) every `ticks` timer ticks; calling it again changes op and period.  0, or 1 on failure.
   Run OW32_INTERRUPT_SETUP() in the core first. */
extern unsigned short far pascal OW32TIMERSTART(unsigned short op, unsigned short ticks);
/* Remove the timer; does nothing if it is not running.  0, or 1 on failure. */
extern unsigned short far pascal OW32TIMERSTOP(void);

#endif
