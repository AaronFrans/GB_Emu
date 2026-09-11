#include <cpu.h>
#include <emu.h>

#include <bus.h>

#include "stack.h"


// process CPU instructions...

// ------ HELPERS ------

//Check zero and carry flags and compare them
//to the current instructions requirement
static bool check_cond(const cpu_context *ctx) {
    const bool z = CPU_FLAG_Z;
    const bool c = CPU_FLAG_C;

    switch (ctx->cur_inst->cond) {
        case CT_NONE:
            return true;
        case CT_C:
            return c;
        case CT_NC:
            return !c;
        case CT_Z:
            return z;
        case CT_NZ:
            return !z;
    }

    return false;
}

// Set the flags for the cpu
static void cpu_set_flags(cpu_context *ctx, const int8_t z, const int8_t n, const int8_t h, const int8_t c) {
    if (z != -1) {
        BIT_SET(ctx->regs.f, 7, z);
    }
    if (n != -1) {
        BIT_SET(ctx->regs.f, 6, n);
    }
    if (h != -1) {
        BIT_SET(ctx->regs.f, 5, h);
    }
    if (c != -1) {
        BIT_SET(ctx->regs.f, 4, c);
    }
}

static void goto_addr(cpu_context *ctx, u16 addr, bool pushpc) {
    if (check_cond(ctx)) {
        if (pushpc) {
            emu_cycles(2);
            stack_push16(ctx->regs.pc);
        }
        ctx->regs.pc = addr;
        emu_cycles(1);
    }
}

// ------ INSTRUCTIONS ------

//Used for invalid instructions, should not be called
static void proc_none(cpu_context *ctx) {
    printf("INVALID INSTRUCTION!\n");
    exit(-7);
}

// No-Op -> Does nothing
static void proc_nop(cpu_context *ctx) {
}

// Disables IME (interrupt master enable) flag
static void proc_di(cpu_context *ctx) {
    ctx->int_master_enabled = false;
}

// Load fetched data into register 1
static void proc_ld(cpu_context *ctx) {
    if (ctx->dest_is_mem) {
        // LD (BC), A for instance...

        if (ctx->cur_inst->reg_2 >= RT_AF) {
            //if 16 bit register...
            emu_cycles(1);
            bus_write16(ctx->mem_dest, ctx->fetched_data);
        }
        else {
            bus_write(ctx->mem_dest, ctx->fetched_data);
        }

        return;
    }

    if (ctx->cur_inst->mode == AM_HL_SPR) {
        const u8 hflag = (cpu_read_reg(ctx->cur_inst->reg_2) & 0xF) +
            (ctx->fetched_data & 0xF) >= 0x10;

        const u8 cflag = (cpu_read_reg(ctx->cur_inst->reg_2) & 0xFF) +
            (ctx->fetched_data & 0xFF) >= 0x100;

        cpu_set_flags(ctx, 0, 0, hflag, cflag);
        cpu_set_reg(ctx->cur_inst->reg_1, cpu_read_reg(ctx->cur_inst->reg_2) + (char)ctx->fetched_data);
    }

    cpu_set_reg(ctx->cur_inst->reg_1, ctx->fetched_data);
}

// Write into reg a when reg 1 of the current instruction is reg a
// otherwise read the value of reg a and write to the correct bus address
static void proc_ldh(cpu_context *ctx) {
    if (ctx->cur_inst->reg_1 == RT_A) {
        cpu_set_reg(ctx->cur_inst->reg_1, bus_read(0xFF00 | ctx->fetched_data));
    }
    else {
        bus_write(0xFF00 | ctx->fetched_data, ctx->regs.a);
    }

    emu_cycles(1);
}

// XOR register A with the lower byte of the fetched data
// Then sets the zero flag, and clears the other flags
static void proc_xor(cpu_context *ctx) {
    ctx->regs.a ^= ctx->fetched_data & 0x00FF;
    cpu_set_flags(ctx, ctx->regs.a == 0, 0, 0, 0);
}

// Jumps to the address in fetched data,
// if the instruction's condition is met.
static void proc_jp(cpu_context *ctx) {
    goto_addr(ctx, ctx->fetched_data, false);
}

// Jumps to the address relative to the current pc
// based on the fetched data (can be negative),
// if the instruction's condition is met
static void proc_jr(cpu_context *ctx) {
    char rel = (char)(ctx->fetched_data & 0xFF);
    u16 addr = ctx->regs.pc + rel;
    goto_addr(ctx, addr, false);
}

// Jumps to the address in fetched data,
// while pushing pc to the stack,
// if the instruction's condition is met.
static void proc_call(cpu_context *ctx) {
    goto_addr(ctx, ctx->fetched_data, true);
}

// Jumps to the address in fetched data,
// while pushing pc to the stack,
// if the instruction's condition is met.
static void proc_rst(cpu_context *ctx) {
    goto_addr(ctx, ctx->cur_inst->param, true);
}

static void proc_ret(cpu_context *ctx) {
    if (ctx->cur_inst->cond != CT_NONE) {
        emu_cycles(1);
    }

    if (check_cond(ctx)) {
        const u16 lo = stack_pop();
        emu_cycles(1);
        const u16 hi = stack_pop();
        emu_cycles(1);

        const u16 value = (hi << 8 ) | lo;
        ctx->regs.pc = value;


        emu_cycles(1);
    }
}

static void proc_reti(cpu_context *ctx) {\
    ctx->int_master_enabled = true;
    proc_ret(ctx);
}

// Pop the stack
static void proc_pop(cpu_context *ctx) {
    const u16 lo = stack_pop();
    emu_cycles(1);
    const u16 hi = stack_pop();
    emu_cycles(1);

    const u16 value = (hi << 8) | lo;

    cpu_set_reg(ctx->cur_inst->reg_1, value);

    if (ctx->cur_inst->reg_1 == RT_AF) {
        cpu_set_reg(ctx->cur_inst->reg_1, value & 0xFFF0);
    }
}

// Push to the stack
static void proc_push(cpu_context *ctx) {
    const u16 hi = (cpu_read_reg(ctx->cur_inst->reg_1) >> 8) & 0xFF;
    emu_cycles(1);
    stack_push(hi);

    const u16 lo = cpu_read_reg(ctx->cur_inst->reg_1) & 0xFF;
    emu_cycles(1);
    stack_push(lo);


    emu_cycles(1);
}

static IN_PROC processors[] = {
    [IN_NONE] = proc_none,
    [IN_NOP] = proc_nop,
    [IN_LD] = proc_ld,
    [IN_LDH] = proc_ldh,
    [IN_JP] = proc_jp,
    [IN_JR] = proc_jr,
    [IN_CALL] = proc_call,
    [IN_RET] = proc_ret,
    [IN_RST] = proc_rst,
    [IN_RETI] = proc_reti,
    [IN_DI] = proc_di,
    [IN_POP] = proc_pop,
    [IN_PUSH] = proc_push,
    [IN_XOR] = proc_xor,
};



IN_PROC inst_get_processor(const in_type type) {
    return processors[type];
}