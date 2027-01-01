SETC R1 hello. CALL print.

// KERNEL BUDGET TOTAL  0x000-0x3FF
// KERNEL CODE          0x000-0x1FF
// - COMMAND DETECTOR   0x1F0-0x1FF
// KERNEL SCRATCH       0x200-0x2FF
// - KEYBOARD SCRATCH   0x300-0x37F
// - EMPTY              0x380-0x3FF

// Kernel Loop
MARK cmdline.
    SETC R1 arrow. CALL print.
MARK read.
    SETC R1 0xFF1.  LOAD R0 R1.  ANDC R0 1. YEQL R0 read.         // keep asking for a key
    SETC R1 0xFF0.  LOAD R0 R1.                                   // wait for a key
    SETC R2 10.     SUBN R2 R0.  YEQL R2 read.                    // ignore Enter
    SETC R2 104.    SUBN R2 R0.  YEQL R2 help.                    // 'h'
    SETC R2 113.    SUBN R2 R0.  YEQL R2 quit.                    // 'q'
    SETC R2 114.    SUBN R2 R0.  YEQL R2 reboot.                  // 'r'
    SETC R2 49.     SUBN R2 R0.  YEQL R2 shell.                   // '1'
    SETC R2 50.     SUBN R2 R0.  YEQL R2 program1.                // '2'

    SETC R1 unknown. CALL print.
    JUMP cmdline.
MARK quit.
    SETC R1 goodbye. CALL print. HALT.
MARK reboot.
    JUMP reboot_func.
MARK shell.
    JUMP shell_func.
MARK program1.
    JUMP program1_func.
MARK help.
    JUMP help_func.

MARK reboot_func.
    SETC R0 0xF00.
    PUSH R0.
    RETN.

MARK help_func.
    SETC R1 help_text. CALL print.
    JUMP cmdline.
    

MARK shell_func.
    SETC R0 0x400.
    PUSH R0.
    RETN.

MARK program1_func.
    SETC R0 0x800.
    PUSH R0.
    RETN.

// Print (always below everything)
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

MARK hello. TEXT "Welcome to the ROS Kernel!\nType h then ENTER for help.\n".
MARK arrow. TEXT "(KERNEL)> ".
MARK goodbye. TEXT "Thank you for using ROS!\n".

MARK unknown. TEXT "Unknown command. Try again.\n".
MARK echo_text. TEXT "Echo'd \n".

MARK help_text.
TEXT "COMMAND LIST: h - help | q - quit | r - reboot | 1 - shell | 2 - test program for a delay timer\n".