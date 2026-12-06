# SPDX-License-Identifier: GPL-3.0-or-later
# Lese-Prozeduren für identify.sh und dump_flash.sh.
#
# Ausgaben beginnen mit "E1 SCHLUESSEL=WERT" und werden von e1_idinfo.py bzw.
# den Shell-Skripten ausgewertet. Es gibt hier nur Lesezugriffe; einzige
# Ausnahme ist e1_rmw32 (Debug-Register DBGMCU_APB1_FZ und DEMCR, kein Flash).

proc e1_rd32 {addr} {
	return [lindex [e1.cpu read_memory $addr 32 1] 0]
}

# Einzige Schreibstelle: Read-Modify-Write eines 32-Bit-Debug-Registers aus
# einer festen Liste (DBGMCU_APB1_FZ, DEMCR) – kein Flash, keine Option Bytes.
# Ersetzt "mmw", das nicht jeder OpenOCD-Build kennt.
proc e1_rmw32 {addr setbits clearbits} {
	if {$addr ni {0xE0042008 0xE000EDFC}} {
		error "e1_rmw32: Adresse $addr nicht erlaubt"
	}
	set v [expr {([e1_rd32 $addr] & ~$clearbits) | $setbits}]
	e1.cpu write_memory $addr 32 [list $v]
}

# Liest ein 32-Bit-Wort; bei Fehler "FEHLER" statt Abbruch.
proc e1_try32 {addr} {
	if {[catch {e1_rd32 $addr} v]} {
		return "FEHLER"
	}
	return [format "0x%08x" $v]
}

# Nach dem Reset sofort anhalten (Vector Catch auf den Reset-Vektor):
# Es läuft kein einziger Befehl der Originalfirmware.
proc e1_reset_halt {} {
	global E1_RESET_MANUELL
	if {[info exists E1_RESET_MANUELL] && $E1_RESET_MANUELL} {
		return [e1_manual_halt]
	}
	if {[catch {reset halt} err]} {
		echo "E1 RESET_HALT=FEHLER"
		echo "E1 RESET_HALT_MELDUNG=$err"
		return 0
	}
	echo "E1 RESET_HALT=OK"
	echo "E1 ZUSTAND=[e1.cpu curstate]"
	return 1
}

# Reset von Hand (E1_RESET_MANUELL=1): Beim ST-Link-Klon des E1 zieht der
# RST-Pin NRST nicht. "reset halt" setzt dann keinen Reset, gibt aber C_HALT
# frei – die Originalfirmware liefe an und belegte PA13/PA14. Stattdessen:
# Ist der Kern schon angehalten, nichts tun. Sonst Vector Catch auf den Reset
# setzen (DEMCR, Debug-Register) und bis 30 s warten, bis der Nutzer den
# gedrückten Taster RST1 loslässt und der Kern am Reset-Vektor hält.
proc e1_manual_halt {} {
	catch {poll}
	if {[e1.cpu curstate] ne "halted"} {
		if {[catch {e1_rmw32 0xE000EDFC 0x01000001 0} err]} {
			echo "E1 RESET_HALT=FEHLER"
			echo "E1 RESET_HALT_MELDUNG=$err"
			return 0
		}
		for {set i 0} {$i < 300} {incr i} {
			catch {poll}
			if {[e1.cpu curstate] eq "halted"} {
				break
			}
			sleep 100
		}
	}
	if {[e1.cpu curstate] ne "halted"} {
		echo "E1 RESET_HALT=FEHLER"
		echo "E1 RESET_HALT_MELDUNG=kein Halt (RST1 losgelassen?)"
		return 0
	}
	echo "E1 RESET_HALT=OK"
	echo "E1 ZUSTAND=halted"
	return 1
}

proc e1_identify {} {
	e1_reset_halt
	echo "E1 IDCODE=[e1_try32 0xE0042000]"
	echo "E1 CPUID=[e1_try32 0xE000ED00]"
	# 0x1FFF7A22 (16 Bit, Flashgröße in KiB) als ausgerichtetes 32-Bit-Wort ab
	# 0x1FFF7A20 lesen; der Wert steht in den oberen 16 Bit.
	echo "E1 FLASHSIZE_WORD=[e1_try32 0x1FFF7A20]"
	echo "E1 UID0=[e1_try32 0x1FFF7A10]"
	echo "E1 UID1=[e1_try32 0x1FFF7A14]"
	echo "E1 UID2=[e1_try32 0x1FFF7A18]"
	echo "E1 OPTCR=[e1_try32 0x40023C14]"
	echo "E1 IDENTIFY=ENDE"
}

# DBGMCU_APB1_FZ |= DBG_IWDG_STOP | DBG_WWDG_STOP: Watchdogs zählen während
# des Halts nicht weiter (sonst könnte ein per Option Byte erzwungener
# Hardware-Watchdog den Chip mitten im Abzug zurücksetzen). Reines Debug-
# Register, wird nur nach erkannter STM32F4-Kennung aufgerufen.
proc e1_freeze_watchdog {} {
	if {[catch {e1_rmw32 0xE0042008 0x00001800 0} err]} {
		echo "E1 WDG_FREEZE=FEHLER"
	} else {
		echo "E1 WDG_FREEZE=OK"
	}
}

# Ein Lesedurchgang: interner Flash, OTP-/Systembereich, Option Bytes.
proc e1_dump {outdir tag flash_bytes} {
	if {![e1_reset_halt]} {
		echo "E1 DUMP=FEHLER"
		return
	}
	e1_freeze_watchdog
	echo "E1 IDCODE=[e1_try32 0xE0042000]"
	echo "E1 OPTCR=[e1_try32 0x40023C14]"
	set ok 1
	foreach {name addr size} [list \
		flash       0x08000000 $flash_bytes \
		otp         0x1FFF7800 528 \
		optionbytes 0x1FFFC000 16] {
		set file "$outdir/${name}_pass$tag.bin"
		if {[catch {dump_image $file $addr $size} err]} {
			echo "E1 DUMP_$name=FEHLER"
			echo "E1 DUMP_${name}_MELDUNG=$err"
			set ok 0
		} else {
			echo "E1 DUMP_$name=OK"
		}
	}
	# Wurde der Chip währenddessen zurückgesetzt, wäre er nicht mehr angehalten.
	echo "E1 ZUSTAND_NACH_ABZUG=[e1.cpu curstate]"
	if {$ok} {
		echo "E1 DUMP=OK"
	} else {
		echo "E1 DUMP=FEHLER"
	}
}
