SETC R1 hello. CALL print.

MARK cmdline.
    SETC R3 0x300.
    SETC R1 arrow.  CALL print.
MARK read.
    SETC R1 0xFF1.  LOAD R0 R1.  ANDC R0 1.     YEQL R0 read.     // keep asking for a key
    SETC R1 0xFF0.  LOAD R0 R1.                                   // wait for a key
    SETC R2 10.     SUBN R2 R0.  YEQL R2 empty.                   // Enter
    SETC R2 104.    SUBN R2 R0.  YEQL R2 help.                    // 'h'
    SETC R2 113.    SUBN R2 R0.  YEQL R2 quit.                    // 'q'
    SETC R2 101.    SUBN R2 R0.  YEQL R2 echo.                    // 'e'

    SETC R1 unknown. CALL print.
    JUMP cmdline.
MARK empty.
    // Check if it is still 0x300 to not do a duplicate arrow.
    SETC R2 0x300. SUBN R2 R3. YEQL R2 read. JUMP terminate.
MARK terminate.
    SETC R2 0.          STOR R2 R3.
    // SETC R1 0x300.   CALL print.
    SETC R1 bot_bun.    CALL print.
    JUMP cmdline.
MARK quit.
    SETC R1 goodbye.    CALL print.
    SETC R0 0.          PUSH R0.        RETN.
MARK help.
    JUMP help_func.

MARK echo.
    SETC R1 echo_arrow. CALL print.
MARK echo_print.
    SETC R1 0xFF1.  LOAD R0 R1.  ANDC R0 1. YEQL R0 echo_print.
    SETC R1 0xFF0.  LOAD R0 R1.
    SETC R2 10.     SUBN R2 R0.  YEQL R2 cmdjump.
    SETC R2 113.    SUBN R2 R0.  YEQL R2 quit.

    STOR R0 R3.
    ADDC R3 1.
    SETC R1 0xFF0.  STOR R0 R1.
    JUMP echo_print.
MARK cmdjump.
    SETC R2 0x300. SUBN R2 R3. YEQL R2 echo_print. JUMP terminate.

MARK help_func.
    SETC R1 help_text. CALL print.
    JUMP cmdline.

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

MARK hello.   TEXT "Welcome to the Shell!\nType h then ENTER for help.\n".
MARK arrow.   TEXT "(SHELL)> ".
MARK echo_arrow.   TEXT "(SHELL:ECHO)> ".
MARK goodbye. TEXT "Going back to the kernel...\n".
MARK unknown. TEXT "Unknown command. Try again.\n".

MARK bot_bun. TEXT "\n".

MARK help_text.
TEXT "COMMAND LIST: h - help | q - back to kernel | e - echo program\n".