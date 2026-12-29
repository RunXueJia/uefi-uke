/**
  Copyright (c) 2012-2013, ARM Limited. All rights reserved.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <Library/PrintLib.h>
#include <Library/SerialPortLib.h>

#include "Sec.h"

VOID
SecCommonExceptionEntry (
  IN UINT32 Type,
  IN UINTN  LR)
{
  CHAR8  Buffer[180];
  UINTN  CharCount;
  UINT64 Esr = 0;
  UINT64 Far = 0;
  UINT64 Sp  = 0;
  UINT64 CntFreq = 0;
  UINT64 CntStart = 0;
  UINT64 CntNow = 0;

  __asm__ volatile ("mrs %0, esr_el1" : "=r" (Esr));
  __asm__ volatile ("mrs %0, far_el1" : "=r" (Far));
  __asm__ volatile ("mov %0, sp"      : "=r" (Sp));

  // Set Exception Message (include ESR/FAR/SP so any rare SEC fault is immediately diagnosable)
  switch (Type) {
    case EXCEPT_AARCH64_SYNCHRONOUS_EXCEPTIONS:
      CharCount = AsciiSPrint (Buffer, sizeof (Buffer), "Synchronous Exception at 0x%llx (ESR=0x%llx FAR=0x%llx SP=0x%llx)\n", LR, Esr, Far, Sp);
      break;

    case EXCEPT_AARCH64_IRQ:
      CharCount = AsciiSPrint (Buffer, sizeof (Buffer), "IRQ Exception at 0x%llx (ESR=0x%llx)\n", LR, Esr);
      break;

    case EXCEPT_AARCH64_FIQ:
      CharCount = AsciiSPrint (Buffer, sizeof (Buffer), "FIQ Exception at 0x%llx (ESR=0x%llx)\n", LR, Esr);
      break;

    case EXCEPT_AARCH64_SERROR:
      CharCount = AsciiSPrint (Buffer, sizeof (Buffer), "SError/Abort Exception at 0x%llx (ESR=0x%llx FAR=0x%llx)\n", LR, Esr, Far);
      break;

    default:
      CharCount = AsciiSPrint (Buffer, sizeof (Buffer), "Unknown Exception at 0x%llx (ESR=0x%llx FAR=0x%llx)\n", LR, Esr, Far);
      break;
  }

  // Show Exception Message
  SerialPortWrite ((UINT8 *)Buffer, CharCount);

  // Auto-recover via PSCI SYSTEM_RESET after ~1.5 s instead of hanging permanently
  CharCount = AsciiSPrint (Buffer, sizeof (Buffer), "Auto-resetting via PSCI in 1.5s...\n");
  SerialPortWrite ((UINT8 *)Buffer, CharCount);

  __asm__ volatile ("mrs %0, cntfrq_el0" : "=r" (CntFreq));
  __asm__ volatile ("mrs %0, cntpct_el0" : "=r" (CntStart));
  if (CntFreq == 0) {
    CntFreq = 19200000ULL;
  }
  do {
    __asm__ volatile ("mrs %0, cntpct_el0" : "=r" (CntNow));
  } while ((CntNow - CntStart) < (CntFreq + (CntFreq >> 1)));

  {
    register UINT64 X0 __asm__ ("x0") = 0x84000009ULL; // PSCI_SYSTEM_RESET
    __asm__ volatile ("smc #0" : "+r" (X0) : : "x1", "x2", "x3", "memory");
  }

  // Fallback if PSCI reset does not return
  CpuDeadLoop ();
}
