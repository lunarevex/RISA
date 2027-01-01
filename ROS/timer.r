SETC R0 3.      SETC R1 0xFF1.      STOR R0 R1.
SETC R1 a.  CALL print.

SETC R1 0xFF7.
SETC R0 200. STOR R0 R1.     // 2 seconds
MARK wait.
    LOAD R0 R1.
    NEQL R0 wait.

SETC R1 b.  CALL print.

MARK quit.
    SETC R1 bot_bun. CALL print.
    SETC R0 0.  JREG R0.

// KERNEL COMMANDS

MARK print.
    SETC R0 0x004. JREG R0.

MARK a. TEXT "Wait a minute...".
MARK b. TEXT " BOOM!".

MARK bot_bun. TEXT "\n".