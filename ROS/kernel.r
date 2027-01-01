JUMP kernel_start.
JUMP print.
JUMP compare.
JUMP clear_screen.

// IMPORTANT: HARDWARE INTERRUPT IS HARDCODED AT 0x010 AND FIRES EVERY 50MS. DO NOT CHANGE!
// It cannot be jump due to JUMP having SETC so I just set it here immediately.
MARK interrupt.
    PUSH R0. PUSH R1. PUSH R2. PUSH R3.

    // Kernel Background Task (anything here always runs even when another program is running)

    POPO R3. POPO R2. POPO R1. POPO R0.
    ENDI. RETN.          

// UP ABOVE ARE ALL KERNEL INSTRUCTION TEMPLATES! THEY WORK IN AN INCREMENT OF 4
// e.g. the first jump is 0x000, second is 0x004, etc.

// KERNEL BUDGET TOTAL  0x000-0x3FF
// KERNEL CODE          0x000-0x1FF
// - COMMAND DETECTOR   0x1F0-0x1FF
// KERNEL SCRATCH       0x200-0x2FF
// - KEYBOARD SCRATCH   0x300-0x37F
// - EMPTY              0x380-0x3FF

MARK kernel_start.
    DNDI.
    SETC R0 1.      SETC R1 0xFF1.      STOR R0 R1.
    SETC R1 hello. CALL print.

// Kernel Loop
MARK cmdline.
    SETC R3 0x300.
    SETC R1 arrow.
    CALL print.

MARK read.
    SETC R1 0xFF1.  LOAD R0 R1.  ANDC R0 1. YEQL R0 read.            // keep asking for a key
    SETC R1 0xFF0.  LOAD R0 R1.                                      // wait for a key
    SETC R2 10.     SUBN R2 R0.  YEQL R2 check.                      // Enter
    SETC R2 8.      SUBN R2 R0.  YEQL R2 backspace.                  // Backspace

    STOR R0 R3.
    ADDC R3 1.
    SETC R1 0xFF0.  STOR R0 R1.
    JUMP read.
MARK backspace.
    SETC R2 0x300.  SUBN R2 R3.  YEQL R2 read.      // STOP ITS ALREADY EMPTY DAMMIT
    SUBC R3 1.
    SETC R1 0xFF0.  STOR R0 R1.                     // erase a character
    JUMP read.
MARK check.
    SETC R2 0x300.      SUBN R2 R3.     YEQL R2 cmdline.
    SETC R2 0.          STOR R2 R3.
    SETC R1 bot_bun.    CALL print.

    SETC R1 0x300. SETC R2 cmd_clear.  CALL compare. YEQL R0 clear.
    SETC R1 0x300. SETC R2 cmd_help.   CALL compare. YEQL R0 help.
    SETC R1 0x300. SETC R2 cmd_quit.   CALL compare. YEQL R0 quit.
    SETC R1 0x300. SETC R2 cmd_reboot. CALL compare. YEQL R0 reboot.
    SETC R1 0x300. SETC R2 cmd_shell.  CALL compare. YEQL R0 shell.
    SETC R1 0x300. SETC R2 cmd_prog1.  CALL compare. YEQL R0 program1.
    SETC R1 0x300. SETC R2 cmd_prog2.  CALL compare. YEQL R0 program2.

    SETC R1 unknown. CALL print.
    JUMP cmdline.
MARK clear.
    CALL clear_screen.
    JUMP cmdline.

MARK help.
    SETC R1 help_text. CALL print.
    JUMP cmdline.
MARK quit.
    SETC R1 goodbye.    CALL print.
    SETC R1 0xFF7.      SETC R0 200.        STOR R0 R1.
MARK quit_wait.
    LOAD R0 R1.         NEQL R0 quit_wait.
    HALT.
MARK reboot.
    CALL clear_screen.
    SETC R1 0xFF6. LOAD R0 R1.
    SETC R0 0xF00. JREG R0.

// PROGRAMS

MARK shell.
    SETC R0 0.      SETC R1 0xFF8.  STOR R0 R1.     // bank select
    ENDI.
    SETC R0 0x400.  JREG R0.                        // jump to current bank

MARK program1.
    SETC R0 1.      SETC R1 0xFF8.  STOR R0 R1.
    ENDI.
    SETC R0 0x400.  JREG R0.

MARK program2.
    SETC R0 2.      SETC R1 0xFF8.  STOR R0 R1.
    ENDI.
    SETC R0 0x400. JREG R0.

// KERNEL COMMAND LIST

MARK compare.
    LOAD R0 R1. LOAD R3 R2. SUBN R0 R3.     // compare the R1 and R2 we got in check
    NEQL R0 compare_nah.
    YEQL R3 compare_yay.

    ADDC R1 1.
    ADDC R2 1.
    JUMP compare.
MARK compare_yay.
    SETC R0 0.
    RETN.
MARK compare_nah.
    SETC R0 1.
    RETN.


MARK print.
    SETC R2 0xFF0.
MARK next.
    LOAD R0 R1.
    YEQL R0 done.
    STOR R0 R2.
    ADDC R1 1.
    JUMP next.
MARK done.
    RETN.

MARK clear_screen.
    SETC R0 12. SETC R1 0xFF0. STOR R0 R1.
    SETC R0 0.  SETC R1 0xFF5. STOR R0 R1.
    RETN.

MARK hello. TEXT "Welcome to the ROS Kernel!\nType help then ENTER for help.\n".
MARK arrow. TEXT "(KERNEL)> ".
MARK goodbye. TEXT "Thank you for using ROS!\n".

MARK unknown. TEXT "Unknown command. Try again.\n".

MARK echo_text. TEXT "Echo'd \n".
MARK bot_bun. TEXT "\n".

MARK help_text.
TEXT "COMMAND LIST: clear | help | quit | reboot | shell | timertest | happynewyear\n".

MARK cmd_clear.  TEXT "clear".
MARK cmd_help.   TEXT "help".
MARK cmd_quit.   TEXT "quit".
MARK cmd_reboot. TEXT "reboot".
MARK cmd_shell.  TEXT "shell".
MARK cmd_prog1.  TEXT "timertest".
MARK cmd_prog2.  TEXT "happynewyear".
