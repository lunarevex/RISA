SETC R1 hello. CALL print.

// a better but longer call for far commands
// SETC R0 after_print.    
// PUSH R0.                // go back to after_print after print 
// SETC R0 print.          // R0 becomes print
// JREG R0.                // print subroutine then comes back below
// MARK after_print.

MARK cmdline.
    SETC R3 0x780.
    SETC R1 arrow. CALL print.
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
    SETC R2 0x780.  SUBN R2 R3.  YEQL R2 read.      // STOP ITS ALREADY EMPTY DAMMIT
    SUBC R3 1.
    SETC R1 0xFF0.  STOR R0 R1.                     // erase a character
    JUMP read.
MARK check.
    SETC R2 0x780.      SUBN R2 R3.             YEQL R2 cmdline.
    SETC R2 0.          STOR R2 R3.

    SETC R1 bot_bun.    CALL print.

    SETC R1 0x780. SETC R2 cmd_clear.  CALL compare. YEQL R0 clear.
    SETC R1 0x780. SETC R2 cmd_help.   CALL compare. YEQL R0 help.
    SETC R1 0x780. SETC R2 cmd_quit.   CALL compare. YEQL R0 quit.
    SETC R1 0x780. SETC R2 cmd_echo.   CALL compare. YEQL R0 echo.

    SETC R1 unknown. CALL print.
    JUMP cmdline.

MARK clear.
    SETC R0 12. SETC R1 0xFF0. STOR R0 R1.
    SETC R0 0.  SETC R1 0xFF5. STOR R0 R1.
    JUMP cmdline.
MARK help.
    SETC R1 help_text. CALL print.
    JUMP cmdline.
MARK quit.
    SETC R1 goodbye.    CALL print.
    SETC R0 0.          JREG R0.

MARK echo.
    SETC R3 0x780.
    SETC R1 help_echo. CALL print.
    SETC R1 bot_bun. CALL print.
    SETC R1 echo_arrow. CALL print.
MARK echo_print.
    SETC R1 0xFF1.  LOAD R0 R1.  ANDC R0 1. YEQL R0 echo_print.
    SETC R1 0xFF0.  LOAD R0 R1.

    SETC R2 10.        SUBN R2 R0.  YEQL R2 cmdjump.       // Enter
    SETC R2 8.         SUBN R2 R0.  YEQL R2 echo_back.     

    STOR R0 R3.
    ADDC R3 1.
    SETC R1 0xFF0.  STOR R0 R1.
    JUMP echo_print.
MARK echo_back.
    SETC R2 0x780.  SUBN R2 R3.  YEQL R2 echo_print.      // STOP ITS ALREADY EMPTY DAMMIT
    SUBC R3 1.
    SETC R1 0xFF0.  STOR R0 R1.                           // erase a character
    JUMP echo_print.
MARK echo_quit.
    SETC R1 bot_bun. CALL print. JUMP cmdline.
MARK cmdjump.
    SETC R2 0x780.      SUBN R2 R3.         YEQL R2 echo_print.
    SETC R2 0.          STOR R2 R3.                                             // terminator   

    SETC R1 0x780.      SETC R2 cmd_quit.   CALL compare.       YEQL R0 echo_quit.

    SETC R1 bot_bun.    CALL print.
    SETC R1 0x780.      CALL print.
    SETC R1 bot_bun.    CALL print.
    SETC R3 0x780.
    JUMP echo.

MARK compare.
    LOAD R0 R1.             LOAD R3 R2.     SUBN R0 R3.     // compare the R1 and R2 we got in check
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

MARK hello.         TEXT "Welcome to the Shell!\nType help then ENTER for help.\n".
MARK arrow.         TEXT "(SHELL)> ".
MARK echo_arrow.    TEXT "(SHELL:ECHO)> ".
MARK goodbye.       TEXT "Going back to the kernel...\n".
MARK unknown.       TEXT "Unknown command. Try again.\n".

MARK bot_bun.       TEXT "\n".

MARK help_echo.     TEXT "Type quit then press ENTER to quit.".
MARK help_text.
TEXT "COMMAND LIST: clear | help | quit | echo\n".

MARK cmd_clear. TEXT "clear".
MARK cmd_help. TEXT "help".
MARK cmd_echo. TEXT "echo".
MARK cmd_quit. TEXT "quit".