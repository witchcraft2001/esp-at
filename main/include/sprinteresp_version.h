/*
 * SprinterESP firmware revision, printed by AT+GMR (main/app_main.c) as
 *
 *   SprinterESP:r<revision> <date> <patches>
 *
 * after the "Bin version" line, so two images that both say ESP-AT 2.2.2
 * can be told apart on the card.  Raise the revision, set the date and
 * extend the patch list with every change to the firmware.  NETUP picks its
 * ESP-AT profile with AT+SYSSTORE?, not from AT+GMR, so the line is for
 * people (NETPROBE, WTERM) only.
 *
 *   r1  2026-08-23  uart-cts-pinmux   AT+UART_CUR/DEF mode 3 maps GPIO13/15
 *                                     (commit f4fd0178; no SprinterESP line)
 *   r2  2026-11-26  tx-buffer-lock    passthrough packets no longer overwrite
 *                                     each other in the AT core's transmit
 *                                     buffer (main/at_transparent_tx_fix.c)
 */
#pragma once

#define SPRINTERESP_FW_REVISION "2"
#define SPRINTERESP_FW_DATE     "2026-11-26"
#define SPRINTERESP_FW_PATCHES  "uart-cts-pinmux,tx-buffer-lock"
