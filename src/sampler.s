        AREA |ArcSampler|, CODE, READONLY
        EXPORT |claim_rma|
|claim_rma|
        MOV r3,r0
        MOV r0,#6
        SWI &2001e
        MOVVC r0,r2
        MOVVS r0,#0
        MOVS pc,lr
        EXPORT |free_rma|
|free_rma|
        MOV r2,r0
        MOV r0,#7
        SWI &2001e
        MOVS pc,lr
        EXPORT |install_voice|
|install_voice|
        MOV r1,#0
        SWI &60183
        MOVVC r0,r1
        MOVVS r0,#0
        MOVS pc,lr
        EXPORT |attach_voice|
|attach_voice|
        MOV r1,r0
        MOV r0,#1
        SWI &60185
        MOVVC r0,r1
        MVNVS r0,#0
        MOVS pc,lr
        EXPORT |remove_voice|
|remove_voice|
        MOV r1,r0
        SWI &60184
        MOVS pc,lr

; Position-independent voice generator. The C side copies this entire block
; to the RMA so the sound interrupt never reads application-space memory.
        EXPORT |voice_template|
        EXPORT |voice_end|
|voice_template|
        B fill_samples
        B fill_samples
        B gate_on
        B fill_samples
        LDMFD sp!,{pc}
        LDMFD sp!,{pc}
        LDMFD sp!,{pc}
        DCD voice_name-|voice_template|
        DCD 0
        DCD 0
request
        DCD 0                   ; one pointer to a pair of sample offsets
sound_bank
        DCD 0
voice_name
        DCB "ArcTrek-Samples",0
        ALIGN
gate_on
        LDR r0,request
        CMP r0,#0
        BEQ silence
        LDMIA r0,{r1,r2}
        LDR r0,sound_bank
        ADD r1,r0,r1
        ADD r2,r0,r2
        MOV r3,#0
        B sample_period
fill_samples
        ADD r0,r9,#16
        LDMIA r0,{r1-r3}
sample_period
        MOV r4,r6,LSR #16       ; RISC OS 2/3 pass the period in the configuration word
        AND r4,r4,#255
sample_loop
        CMP r1,r2
        BHS silence
        LDRB r0,[r1]
        STRB r0,[r12],r11
        ADD r3,r3,r4
        ADD r1,r1,r3,LSR #7
        AND r3,r3,#127
        CMP r12,r10
        BLO sample_loop
        ADD r0,r9,#16
        STMIA r0,{r1-r3}
        MOV r0,#8               ; active, continue at next DMA buffer
        LDMFD sp!,{pc}
silence
        MOV r0,#0
zero_tail
        STRB r0,[r12],r11
        CMP r12,r10
        BLO zero_tail
        MOV r0,#2               ; flush both buffers and then go quiet
        LDMFD sp!,{pc}
|voice_end|
        END
