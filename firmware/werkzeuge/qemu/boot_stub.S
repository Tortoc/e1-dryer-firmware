/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * Ersatz-Bootloader nur für die QEMU-Startprobe: verhält sich beim Sprung wie
 * der Referenz-Bootloader (Interrupts gesperrt per CPSID i, VTOR auf die
 * Anwendung, MSP aus deren Vektortabelle, Sprung zum Reset-Vektor).
 */
  .syntax unified
  .cpu cortex-m4
  .thumb

  .section .vektoren, "a"
  .word 0x20001000
  .word start + 1

  .text
  .global start
  .thumb_func
start:
  cpsid i
  ldr r0, =0x08008000
  ldr r1, =0xE000ED08     /* SCB->VTOR */
  str r0, [r1]
  ldr r1, [r0]
  msr msp, r1
  ldr r1, [r0, #4]
  bx r1
