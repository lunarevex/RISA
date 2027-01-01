SETC R1 a.  CALL print.

SETC R1 0xFF7.
SETC R0 200. STOR R0 R1.     // 2 seconds
MARK wait.
    LOAD R0 R1.
    NEQL R0 wait.

SETC R1 b.  CALL print.

MARK quit.
    SETC R1 bot_bun. CALL print.
    SETC R0 0.  PUSH R0.    RETN.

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

MARK a. TEXT "Wait a minute...".
MARK b. TEXT " BOOM!".

MARK bot_bun. TEXT "\n".