/*
 * Code optimisation on the three-address code: the peephole techniques from
 * the notes (week 8). Each pass looks at one or two instructions at a time.
 * The passes repeat until none of them finds anything more to do, because
 * one change often makes another possible:
 *
 *     t1 = 2 * 3          constant folding      t1 = 6
 *     t2 = a + t1         constant propagation  t2 = a + 6
 *     x = t2              copy removal          x = a + 6
 *
 * Every change keeps the program's behaviour. Anything that could fail at
 * run time (division by zero, overflow) is left alone.
 *
 * Every change is also written to a change log (before, after, why), so
 * `rill compile --show-5` can explain each step.
 */
#include "ir/ir.h"
#include "utils/memory.h"

#include <limits.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#define LINE_BUFFER 1600

/* ---------- The change log ---------- */

static const char *const technique_names[OPT_TECHNIQUE_COUNT] = {
    "constant folding",
    "constant propagation",
    "algebraic simplification",
    "strength reduction",
    "redundant copy removed",
    "jump simplified",
    "unused label removed",
    "unreachable code removed",
};

const char *ir_technique_name(IrTechnique technique)
{
    return technique_names[technique];
}

static void record(IrChangeLog *log, IrTechnique technique, const char *before, const char *after,
                   const char *why_format, ...) RILL_PRINTF(5, 6);

static void record(IrChangeLog *log, IrTechnique technique, const char *before, const char *after,
                   const char *why_format, ...)
{
    if (log->count == log->capacity) {
        log->capacity = log->capacity ? log->capacity * 2 : 16;
        log->items = xrealloc(log->items, (size_t)log->capacity * sizeof *log->items);
    }
    char why[LINE_BUFFER];
    va_list args;
    va_start(args, why_format);
    vsnprintf(why, sizeof why, why_format, args);
    va_end(args);

    IrChange *change = &log->items[log->count++];
    change->technique = technique;
    change->before = xstrdup(before);
    change->after = xstrdup(after);
    change->why = xstrdup(why);
}

int ir_change_count(const IrChangeLog *log, IrTechnique technique)
{
    int count = 0;
    for (int i = 0; i < log->count; i++) {
        if (log->items[i].technique == technique) count++;
    }
    return count;
}

void ir_change_log_free(IrChangeLog *log)
{
    for (int i = 0; i < log->count; i++) {
        free(log->items[i].before);
        free(log->items[i].after);
        free(log->items[i].why);
    }
    free(log->items);
    memset(log, 0, sizeof *log);
}

/* ---------- Helpers ---------- */

static bool is_constant(const Operand *op)
{
    return op->kind == OPERAND_NUMBER || op->kind == OPERAND_DECIMAL ||
           op->kind == OPERAND_TEXT || op->kind == OPERAND_FLAG;
}

static bool is_temp(const Operand *op, int temp)
{
    return op->kind == OPERAND_TEMP && op->temp == temp;
}

static bool is_number(const Operand *op, long long value)
{
    return op->kind == OPERAND_NUMBER && op->number == value;
}

/* Instructions that store a value into `result`. */
static bool writes_result(const IrInstr *instr)
{
    return instr->kind == IR_COPY || instr->kind == IR_BINARY ||
           instr->kind == IR_UNARY || instr->kind == IR_TO_DECIMAL;
}

static void remove_instr(IrProgram *ir, int index)
{
    memmove(&ir->items[index], &ir->items[index + 1],
            (size_t)(ir->count - index - 1) * sizeof *ir->items);
    ir->count--;
}

/* Turn an instruction into `result = value`. */
static void make_copy(IrInstr *instr, Operand value)
{
    instr->kind = IR_COPY;
    instr->arg1 = value;
    instr->arg2.kind = OPERAND_NONE;
}

/* The text of one operand, e.g. "t3" or "100", by formatting `x = operand`. */
static void format_value(Operand value, char *buffer, size_t size)
{
    IrInstr copy = { .kind = IR_COPY, .result = { .kind = OPERAND_NONE }, .arg1 = value };
    char line[LINE_BUFFER];
    ir_format_instr(&copy, line, sizeof line);
    snprintf(buffer, size, "%s", line + 3);   /* skip the " = " left by the empty result */
}

/*
 * How many times each temporary is written and read.
 * Most temporaries are written once and read once. The ones made for
 * `and` / `or` are written twice, so the passes below leave them alone.
 */
typedef struct {
    int *writes;
    int *reads;
} TempUsage;

static TempUsage count_temps(const IrProgram *ir)
{
    TempUsage usage;
    usage.writes = xcalloc((size_t)ir->temp_count + 1, sizeof *usage.writes);
    usage.reads = xcalloc((size_t)ir->temp_count + 1, sizeof *usage.reads);
    for (int i = 0; i < ir->count; i++) {
        const IrInstr *instr = &ir->items[i];
        if (writes_result(instr) && instr->result.kind == OPERAND_TEMP) usage.writes[instr->result.temp]++;
        if (instr->arg1.kind == OPERAND_TEMP) usage.reads[instr->arg1.temp]++;
        if (instr->arg2.kind == OPERAND_TEMP) usage.reads[instr->arg2.temp]++;
    }
    return usage;
}

static void free_usage(TempUsage *usage)
{
    free(usage->writes);
    free(usage->reads);
}

/* ---------- Constant folding ---------- */

/* a op b on two numbers, only if the answer fits in a number. */
static bool fold_numbers(Operator op, long long a, long long b, Operand *out)
{
    out->kind = OPERAND_NUMBER;
    switch (op) {
    case OP_ADD:
        if ((b > 0 && a > LLONG_MAX - b) || (b < 0 && a < LLONG_MIN - b)) return false;
        out->number = a + b;
        return true;
    case OP_SUBTRACT:
        if ((b < 0 && a > LLONG_MAX + b) || (b > 0 && a < LLONG_MIN + b)) return false;
        out->number = a - b;
        return true;
    case OP_MULTIPLY:
        if (a != 0 && b != 0) {
            bool overflow = a > 0 ? (b > 0 ? a > LLONG_MAX / b : b < LLONG_MIN / a)
                                  : (b > 0 ? a < LLONG_MIN / b : b < LLONG_MAX / a);
            if (overflow) return false;
        }
        out->number = a * b;
        return true;
    case OP_REMAINDER:
        /* By zero is a runtime error; LLONG_MIN % -1 overflows. Leave both. */
        if (b == 0 || (a == LLONG_MIN && b == -1)) return false;
        out->number = a % b;
        return true;
    default:
        break;
    }

    out->kind = OPERAND_FLAG;
    switch (op) {
    case OP_EQUAL:         out->flag = a == b; return true;
    case OP_NOT_EQUAL:     out->flag = a != b; return true;
    case OP_LESS:          out->flag = a < b;  return true;
    case OP_GREATER:       out->flag = a > b;  return true;
    case OP_LESS_EQUAL:    out->flag = a <= b; return true;
    case OP_GREATER_EQUAL: out->flag = a >= b; return true;
    default:               return false;
    }
}

static bool fold_decimals(Operator op, double a, double b, Operand *out)
{
    out->kind = OPERAND_DECIMAL;
    switch (op) {
    case OP_ADD:      out->decimal = a + b; return true;
    case OP_SUBTRACT: out->decimal = a - b; return true;
    case OP_MULTIPLY: out->decimal = a * b; return true;
    case OP_DIVIDE:
        if (b == 0.0) return false;   /* division by zero is a runtime error */
        out->decimal = a / b;
        return true;
    default:
        break;
    }

    out->kind = OPERAND_FLAG;
    switch (op) {
    case OP_EQUAL:         out->flag = a == b; return true;
    case OP_NOT_EQUAL:     out->flag = a != b; return true;
    case OP_LESS:          out->flag = a < b;  return true;
    case OP_GREATER:       out->flag = a > b;  return true;
    case OP_LESS_EQUAL:    out->flag = a <= b; return true;
    case OP_GREATER_EQUAL: out->flag = a >= b; return true;
    default:               return false;
    }
}

/* Work out a binary operation on two constants. False if it cannot be done safely. */
static bool fold_binary(const IrInstr *instr, Operand *out)
{
    const Operand *a = &instr->arg1;
    const Operand *b = &instr->arg2;
    memset(out, 0, sizeof *out);

    if (a->kind == OPERAND_NUMBER && b->kind == OPERAND_NUMBER) {
        return fold_numbers(instr->op, a->number, b->number, out);
    }
    if (a->kind == OPERAND_DECIMAL && b->kind == OPERAND_DECIMAL) {
        return fold_decimals(instr->op, a->decimal, b->decimal, out);
    }
    bool same_kind = a->kind == b->kind && (a->kind == OPERAND_FLAG || a->kind == OPERAND_TEXT);
    if (same_kind && (instr->op == OP_EQUAL || instr->op == OP_NOT_EQUAL)) {
        bool equal = a->kind == OPERAND_FLAG ? a->flag == b->flag : strcmp(a->name, b->name) == 0;
        out->kind = OPERAND_FLAG;
        out->flag = instr->op == OP_EQUAL ? equal : !equal;
        return true;
    }
    return false;   /* joining text would need new memory; leave it for run time */
}

static bool fold_unary(const IrInstr *instr, Operand *out)
{
    const Operand *a = &instr->arg1;
    memset(out, 0, sizeof *out);

    if (instr->kind == IR_TO_DECIMAL && a->kind == OPERAND_NUMBER) {
        out->kind = OPERAND_DECIMAL;
        out->decimal = (double)a->number;
        return true;
    }
    if (instr->kind != IR_UNARY) return false;
    if (instr->op == OP_NOT && a->kind == OPERAND_FLAG) {
        out->kind = OPERAND_FLAG;
        out->flag = !a->flag;
        return true;
    }
    if (instr->op == OP_NEGATE && a->kind == OPERAND_NUMBER && a->number != LLONG_MIN) {
        out->kind = OPERAND_NUMBER;
        out->number = -a->number;
        return true;
    }
    if (instr->op == OP_NEGATE && a->kind == OPERAND_DECIMAL) {
        out->kind = OPERAND_DECIMAL;
        out->decimal = -a->decimal;
        return true;
    }
    return false;
}

/* t1 = 2 * 3  ->  t1 = 6 */
static void constant_folding(IrProgram *ir, IrChangeLog *log)
{
    for (int i = 0; i < ir->count; i++) {
        IrInstr *instr = &ir->items[i];
        Operand value;
        bool folded = false;
        if (instr->kind == IR_BINARY && is_constant(&instr->arg1) && is_constant(&instr->arg2)) {
            folded = fold_binary(instr, &value);
        } else if ((instr->kind == IR_UNARY || instr->kind == IR_TO_DECIMAL) && is_constant(&instr->arg1)) {
            folded = fold_unary(instr, &value);
        }
        if (!folded) continue;

        char before[LINE_BUFFER], after[LINE_BUFFER];
        bool conversion = instr->kind == IR_TO_DECIMAL;
        ir_format_instr(instr, before, sizeof before);
        make_copy(instr, value);
        ir_format_instr(instr, after, sizeof after);
        if (conversion) {
            record(log, OPT_CONSTANT_FOLDING, before, after,
                   "the value is a constant, so the compiler converts it to a decimal now, "
                   "instead of every time the program runs");
        } else {
            record(log, OPT_CONSTANT_FOLDING, before, after,
                   "every value is a constant, so the compiler works out the answer now, "
                   "instead of every time the program runs");
        }
    }
}

/* ---------- Constant propagation ---------- */

/* t1 = 6 ... a + t1  ->  a + 6  (and the line t1 = 6 goes away) */
static void constant_propagation(IrProgram *ir, IrChangeLog *log)
{
    TempUsage usage = count_temps(ir);
    for (int i = 0; i < ir->count; i++) {
        IrInstr *definition = &ir->items[i];
        if (definition->kind != IR_COPY || definition->result.kind != OPERAND_TEMP) continue;
        int temp = definition->result.temp;
        if (!is_constant(&definition->arg1) || usage.writes[temp] != 1) continue;

        Operand value = definition->arg1;
        char definition_text[LINE_BUFFER], value_text[LINE_BUFFER];
        ir_format_instr(definition, definition_text, sizeof definition_text);
        format_value(value, value_text, sizeof value_text);

        /* Put the value straight into every instruction that reads the temporary. */
        for (int j = 0; j < ir->count; j++) {
            IrInstr *user = &ir->items[j];
            if (!is_temp(&user->arg1, temp) && !is_temp(&user->arg2, temp)) continue;
            char before[2 * LINE_BUFFER], after[LINE_BUFFER];   /* before holds two lines */
            snprintf(before, sizeof before, "%s\n", definition_text);
            ir_format_instr(user, before + strlen(before), sizeof before - strlen(before));
            if (is_temp(&user->arg1, temp)) user->arg1 = value;
            if (is_temp(&user->arg2, temp)) user->arg2 = value;
            ir_format_instr(user, after, sizeof after);
            record(log, OPT_CONSTANT_PROPAGATION, before, after,
                   "t%d always holds %s, so %s is used directly and the line '%s' is no longer needed",
                   temp, value_text, value_text, definition_text);
        }
        remove_instr(ir, i);
        i--;
    }
    free_usage(&usage);
}

/* ---------- Algebraic simplification and strength reduction ---------- */

/* Record the change to `instr` that the caller has just made. */
static void record_rewrite(IrChangeLog *log, IrTechnique technique, const char *before,
                           const IrInstr *instr, const char *why)
{
    char after[LINE_BUFFER];
    ir_format_instr(instr, after, sizeof after);
    record(log, technique, before, after, "%s", why);
}

/*
 * Only on whole numbers: there `x + 0` really is `x`. (For text, `+` joins,
 * and "a" + 0 is "a0".)
 */
static void algebraic_simplification(IrProgram *ir, IrChangeLog *log)
{
    for (int i = 0; i < ir->count; i++) {
        IrInstr *instr = &ir->items[i];
        if (instr->kind != IR_BINARY || instr->type != TYPE_NUMBER) continue;
        Operand a = instr->arg1;
        Operand b = instr->arg2;
        Operator op = instr->op;
        char before[LINE_BUFFER];
        ir_format_instr(instr, before, sizeof before);

        if ((op == OP_ADD || op == OP_SUBTRACT) && is_number(&b, 0)) {
            make_copy(instr, a);
            record_rewrite(log, OPT_ALGEBRAIC, before, instr,
                           op == OP_ADD ? "adding 0 does not change a number"
                                        : "subtracting 0 does not change a number");
        } else if (op == OP_ADD && is_number(&a, 0)) {
            make_copy(instr, b);
            record_rewrite(log, OPT_ALGEBRAIC, before, instr, "adding 0 does not change a number");
        } else if (op == OP_MULTIPLY && (is_number(&a, 1) || is_number(&b, 1))) {
            make_copy(instr, is_number(&b, 1) ? a : b);
            record_rewrite(log, OPT_ALGEBRAIC, before, instr, "multiplying by 1 does not change a number");
        } else if (op == OP_MULTIPLY && (is_number(&a, 0) || is_number(&b, 0))) {
            Operand zero = { .kind = OPERAND_NUMBER, .number = 0 };
            make_copy(instr, zero);
            record_rewrite(log, OPT_ALGEBRAIC, before, instr, "multiplying by 0 always gives 0");
        } else if (op == OP_MULTIPLY && (is_number(&a, 2) || is_number(&b, 2))) {
            Operand x = is_number(&a, 2) ? b : a;
            instr->op = OP_ADD;
            instr->arg1 = x;
            instr->arg2 = x;
            record_rewrite(log, OPT_STRENGTH_REDUCTION, before, instr,
                           "x * 2 is the same as x + x, and adding is cheaper for the machine than multiplying");
        }
    }
}

/* ---------- Copy removal ---------- */

/*
 * t1 = a + b          ->   x = a + b
 * x = t1
 * The temporary only carried the value one line down, so store straight into x.
 */
static void remove_copies(IrProgram *ir, IrChangeLog *log)
{
    TempUsage usage = count_temps(ir);
    for (int i = 0; i + 1 < ir->count; i++) {
        IrInstr *first = &ir->items[i];
        IrInstr *second = &ir->items[i + 1];
        if (!writes_result(first) || first->result.kind != OPERAND_TEMP) continue;
        int temp = first->result.temp;
        if (second->kind != IR_COPY || !is_temp(&second->arg1, temp)) continue;
        if (usage.writes[temp] != 1 || usage.reads[temp] != 1) continue;

        char before[2 * LINE_BUFFER], after[LINE_BUFFER], target[LINE_BUFFER];   /* before holds two lines */
        ir_format_instr(first, before, sizeof before);
        strcat(before, "\n");
        ir_format_instr(second, before + strlen(before), sizeof before - strlen(before));
        format_value(second->result, target, sizeof target);

        first->result = second->result;
        first->type = second->type;
        remove_instr(ir, i + 1);

        ir_format_instr(first, after, sizeof after);
        record(log, OPT_COPY_REMOVAL, before, after,
               "t%d only carried the value to %s on the next line, so the result goes straight into %s",
               temp, target, target);
    }
    free_usage(&usage);
}

/* ---------- Jumps, labels and unreachable code ---------- */

/* True if every instruction from `from` up to label `label` is a label. */
static bool only_labels_until(const IrProgram *ir, int from, int label)
{
    for (int i = from; i < ir->count && ir->items[i].kind == IR_LABEL; i++) {
        if (ir->items[i].label == label) return true;
    }
    return false;
}

/* Record that `instr` is about to be removed. */
static void record_removal(IrChangeLog *log, IrTechnique technique, const IrInstr *instr, const char *why)
{
    char before[LINE_BUFFER];
    ir_format_instr(instr, before, sizeof before);
    record(log, technique, before, "(removed)", "%s", why);
}

/*
 * ifFalse true goto L1   -> removed (it never jumps)
 * ifFalse false goto L1  -> goto L1 (it always jumps)
 * goto L1 / L1:          -> the goto is removed (it jumps to the next line)
 */
static void simplify_jumps(IrProgram *ir, IrChangeLog *log)
{
    for (int i = 0; i < ir->count; i++) {
        IrInstr *instr = &ir->items[i];
        bool conditional = instr->kind == IR_IF_FALSE || instr->kind == IR_IF_TRUE;
        if (conditional && instr->arg1.kind == OPERAND_FLAG) {
            const char *condition = instr->arg1.flag ? "true" : "false";
            bool jumps = instr->kind == IR_IF_TRUE ? instr->arg1.flag : !instr->arg1.flag;
            char before[LINE_BUFFER];
            ir_format_instr(instr, before, sizeof before);
            if (jumps) {
                instr->kind = IR_GOTO;
                instr->arg1.kind = OPERAND_NONE;
                char after[LINE_BUFFER];
                ir_format_instr(instr, after, sizeof after);
                record(log, OPT_JUMP, before, after,
                       "the condition is always %s, so this always jumps: no test is needed", condition);
            } else {
                record(log, OPT_JUMP, before, "(removed)",
                       "the condition is always %s, so this never jumps", condition);
                remove_instr(ir, i);
                i--;
            }
        } else if (instr->kind == IR_GOTO && only_labels_until(ir, i + 1, instr->label)) {
            record_removal(log, OPT_JUMP, instr, "it jumps to the line right after it, so it does nothing");
            remove_instr(ir, i);
            i--;
        }
    }
}

/* A label nothing jumps to does nothing. Removing it can make the code after it unreachable. */
static void remove_unused_labels(IrProgram *ir, IrChangeLog *log)
{
    bool *used = xcalloc((size_t)ir->label_count + 1, sizeof *used);
    for (int i = 0; i < ir->count; i++) {
        if (ir->items[i].kind != IR_LABEL) used[ir->items[i].label] = true;
    }
    for (int i = 0; i < ir->count; i++) {
        if (ir->items[i].kind == IR_LABEL && !used[ir->items[i].label]) {
            record_removal(log, OPT_UNUSED_LABEL, &ir->items[i], "no instruction jumps to this label");
            remove_instr(ir, i);
            i--;
        }
    }
    free(used);
}

/* Code after a `goto` can only run if something jumps to it, so it needs a label. */
static void remove_unreachable(IrProgram *ir, IrChangeLog *log)
{
    for (int i = 0; i < ir->count; i++) {
        if (ir->items[i].kind != IR_GOTO) continue;
        while (i + 1 < ir->count && ir->items[i + 1].kind != IR_LABEL) {
            record_removal(log, OPT_UNREACHABLE, &ir->items[i + 1],
                           "it comes right after a goto and has no label, so the program can never reach it");
            remove_instr(ir, i + 1);
        }
    }
}

void ir_optimize(IrProgram *ir, IrChangeLog *log)
{
    int before;
    do {
        before = log->count;
        constant_folding(ir, log);
        constant_propagation(ir, log);
        algebraic_simplification(ir, log);
        remove_copies(ir, log);
        simplify_jumps(ir, log);
        remove_unused_labels(ir, log);
        remove_unreachable(ir, log);
    } while (log->count != before);
}
