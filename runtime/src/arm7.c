/* ARM7DI interpreter for the AICA sound CPU.
 *
 * Ported from IllbleedRecomp (MIT License, Copyright (c) 2026 Illbleed
 * Recompiled), legacy/aica/arm7.cpp; see THIRD_PARTY_NOTICES.md.
 * C11 port with a direct sound-RAM fast path; semantics unchanged except
 * where noted.  The instruction semantics live in arm7_exec.h, shared with
 * the translated sound driver (arm7x.c).
 */
#define ARM7_EXEC_TU interp   /* arm7_exec.h's local helpers: arm7_set_mode_interp etc. */
#include "arm7_exec.h"

void arm7_set_cpsr(arm7 *a, uint32_t v) { arm7_set_cpsr_i(a, v); }

/* ---- cost models: (memory accesses, internal cycles) per entry of
 * arm7_costs, and the two weights in eighths of an ARM cycle ----
 * ARM7_COST_CURRENT is the model the runtime has always used (A = I = 1
 * cycle; STM and MUL/MULL carry one more cycle than the ARM7 S/N/I counts).
 * ARM7_COST_HW is the ARM7 S/N/I counts with the weights measured on
 * hardware by probe disc 4 (A = 65/8, I = 31/8; tools/dc_timing_probe/
 * results/probe4_analysis.md); LDRH to PC, LDM with PC, MLA/MULL/MLAL,
 * SWP and exception entry follow the counts but were not measured. */
typedef struct { unsigned char acc, ic; } cost_ai;
#define COST_FIELDS(X) X(cond_false) X(dp) X(dp_shift_reg) X(dp_pc) X(mrs) X(msr) X(branch) \
    X(ldr) X(ldr_pc) X(ldrh) X(ldrh_pc) X(str) X(strh) X(ldm) X(ldm_pc) X(stm) X(block_reg) \
    X(mul) X(mla) X(mull) X(mlal) X(mul_m) X(swp) X(swi) X(undef) X(fiq)
typedef struct {
#define X(f) cost_ai f;
    COST_FIELDS(X)
#undef X
} cost_counts;
static const cost_counts k_counts[2] = {
    {   /* ARM7_COST_CURRENT */
        .cond_false = {1, 0}, .dp = {1, 0}, .dp_shift_reg = {0, 1}, .dp_pc = {2, 0}, .mrs = {1, 0},
        .msr = {1, 0}, .branch = {3, 0}, .ldr = {2, 1}, .ldr_pc = {4, 1}, .ldrh = {2, 1},
        .ldrh_pc = {2, 1}, .str = {2, 0}, .strh = {2, 0}, .ldm = {1, 1}, .ldm_pc = {0, 0},
        .stm = {1, 1}, .block_reg = {1, 0}, .mul = {1, 2}, .mla = {0, 0}, .mull = {1, 3},
        .mlal = {0, 0}, .mul_m = {0, 0}, .swp = {3, 1}, .swi = {3, 0}, .undef = {3, 0}, .fiq = {3, 0},
    },
    {   /* ARM7_COST_HW */
        .cond_false = {1, 0}, .dp = {1, 0}, .dp_shift_reg = {0, 1}, .dp_pc = {2, 0}, .mrs = {1, 0},
        .msr = {1, 0}, .branch = {3, 0}, .ldr = {2, 1}, .ldr_pc = {4, 1}, .ldrh = {2, 1},
        .ldrh_pc = {4, 1}, .str = {2, 0}, .strh = {2, 0}, .ldm = {1, 1}, .ldm_pc = {2, 0},
        .stm = {1, 0}, .block_reg = {1, 0}, .mul = {1, 0}, .mla = {0, 1}, .mull = {1, 1},
        .mlal = {0, 1}, .mul_m = {0, 1}, .swp = {3, 1}, .swi = {3, 0}, .undef = {3, 0}, .fiq = {3, 0},
    },
};
static const int k_weights[2][2] = {{8, 8}, {65, 31}};   /* A, I in eighths */

arm7_costs arm7_cost;
static int g_cost_model = -1;

void arm7_set_cost_model(int model) {
    if (model != ARM7_COST_HW) model = ARM7_COST_CURRENT;
    const cost_counts *c = &k_counts[model];
    int A = k_weights[model][0], I = k_weights[model][1];
#define X(f) arm7_cost.f = c->f.acc * A + c->f.ic * I;
    COST_FIELDS(X)
#undef X
    g_cost_model = model;
}

int arm7_cost_model(void) { return g_cost_model < 0 ? ARM7_COST_CURRENT : g_cost_model; }

void arm7_reset(arm7 *a) {
    memset(a->r, 0, sizeof a->r);
    memset(a->bank13, 0, sizeof a->bank13);
    memset(a->usr8, 0, sizeof a->usr8);
    memset(a->fiq8, 0, sizeof a->fiq8);
    memset(a->spsr_bank, 0, sizeof a->spsr_bank);
    a->spsr = 0;
    a->cpsr = ARM7_SVC | ARM7_I | ARM7_F;
    a->fiq_line = 0;
}

void arm7_init(arm7 *a, uint8_t *ram, uint32_t ram_mask, uint32_t ram_limit, const arm7_bus *bus) {
    if (g_cost_model < 0) arm7_set_cost_model(ARM7_COST_CURRENT);
    memset(a, 0, sizeof *a);
    a->ram = ram;
    a->ram_mask = ram_mask;
    a->ram_limit = ram ? ram_limit : 0;
    a->bus = *bus;
    arm7_reset(a);
}

void arm7_set_fiq(arm7 *a, int line) { a->fiq_line = line != 0; }

A7_INLINE int step(arm7 *a) {
    if (a->fiq_line && !(a->cpsr & ARM7_F)) {
        arm7_exception(a, ARM7_FIQ, 0x1C, a->r[15] + 4, 1);
        return arm7_cost.fiq;
    }
    uint32_t addr = a->r[15];
    uint32_t instr = rd32(a, addr);
    a->r[15] = addr + 4;
    a->instructions++;
    return arm7_exec(a, addr, instr);
}

int arm7_step(arm7 *a) { return step(a); }

int arm7_run(arm7 *a, int cycles) {
    int spent = 0;
    while (spent < cycles) spent += step(a);
    return spent;
}

int arm7_run_to(arm7 *a, int cycles, uint32_t stop_pc, int *hit) {
    int spent = 0;
    *hit = 0;
    while (spent < cycles) {
        spent += step(a);
        if (a->r[15] == stop_pc) { *hit = 1; break; }
    }
    return spent;
}
