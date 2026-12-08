        AREA |ArcTrekEntry|, CODE, READONLY
        ENTRY
        IMPORT |game_main|
        EXPORT |start|
|start|
        SWI &10                 ; OS_GetEnv returns application limit in R1
        BIC sp,r1,#3
        BL |game_main|
        MOV r0,#0
        SWI &11                 ; OS_Exit


        EXPORT |write_char|
|write_char|
        SWI 0
        MOVS pc,lr

        EXPORT |wait_vsync|
|wait_vsync|
        MOV r0,#19              ; OS_Byte 19 waits for the next vertical sync
        SWI 6
        MOVS pc,lr

        EXPORT |poll_key|
|poll_key|
        MOV r1,r0               ; INKEY timeout in centiseconds
        MOV r0,#129
        MOV r2,#0
        SWI 6
        CMP r2,#0
        MOVEQ r0,r1
        MOVEQS pc,lr
        CMP r2,#27
        MVNNE r0,#0
        MOVNES pc,lr
        MOV r0,#126
        SWI 6
        MOV r0,#27
        MOVS pc,lr

        EXPORT |mouse_state|
|mouse_state|
        STMFD sp!,{r4,lr}
        MOV r4,r0
        SWI &1C
        STMIA r4,{r0,r1,r2}
        LDMFD sp!,{r4,pc}^

        EXPORT |pointer_shape|
|pointer_shape|
        MOV r1,r0
        MOV r0,#106
        SWI 6
        MOV r0,r1
        MOVS pc,lr

        EXPORT |sound_note|
|sound_note|
        MOV r2,r0               ; pitch, duration supplied by C
        MOV r3,r1
        MOV r0,#1               ; configured system voice on channel one
        MVN r1,#7               ; moderate amplitude
        SWI &60189              ; XSound_Control, optional ROM sound provider
        MOVS pc,lr

        EXPORT |time_cs|
|time_cs|
        SWI &42
        MOVS pc,lr

        EXPORT |open_uri|
|open_uri|
        MOV r1,r0               ; URI_Dispatch takes the URL in R1
        MOV r0,#0
        MOV r2,#0
        SWI &6E381              ; XURI_Dispatch, optional AcornURI module
        MOVVS r0,#0
        ANDVC r0,r0,#1          ; bit 0 set means the request was rejected
        EORVC r0,r0,#1
        MOVS pc,lr

        EXPORT |current_mode|
|current_mode|
        MOV r0,#135
        SWI 6
        MOV r0,r2
        MOVS pc,lr

        EXPORT |vdu_values|
|vdu_values|
        SWI &31
        MOVS pc,lr

        EXPORT |file_length|
|file_length|
        STMFD sp!,{r4,r5,lr}
        MOV r1,r0
        MOV r0,#5
        SWI &20008
        MOVVS r0,#0
        CMP r0,#1
        MOVEQ r0,r4
        MOVNE r0,#0
        LDMFD sp!,{r4,r5,pc}^

        EXPORT |file_save|
|file_save|
        STMFD sp!,{r4,r5,lr}
        ADD r5,r1,r2
        MOV r4,r1
        MOV r1,r0
        MOV r2,#0
        MOV r3,#0
        MOV r0,#0
        SWI &20008
        MOVVC r0,#1
        MOVVS r0,#0
        LDMFD sp!,{r4,r5,pc}^

        EXPORT |file_load|
|file_load|
        STMFD sp!,{r4,r5,lr}
        MOV r2,r1
        MOV r1,r0
        MOV r3,#0
        MOV r0,#255
        SWI &20008
        MOVVC r0,#1
        MOVVS r0,#0
        LDMFD sp!,{r4,r5,pc}^
        END
