/*
 * Intermediate code generation: checked AST -> three-address code.
 *
 * Expressions are broken into one operation per instruction, each result
 * going into a new temporary (t1, t2, ...). Control flow (when, repeat,
 * break, skip, and/or) becomes labels and jumps, as in the course notes:
 *
 *     when (x > 5) { show ("big"): }:        t1 = x > 5
 *                                            ifFalse t1 goto L2
 *                                            print "big"
 *                                        L2:
 */
#include "ir/ir.h"
#include "utils/memory.h"

#include <stdlib.h>
#include <string.h>

/* Where `skip` and `break` jump to inside the nearest loop (NULL outside loops). */
typedef struct {
    int continue_label;
    int break_label;
} LoopLabels;

/* ---------- Building blocks ---------- */

/* Add an instruction and return it so the caller can fill it in. */
static IrInstr *emit(IrProgram *ir, IrKind kind)
{
    if (ir->count == ir->capacity) {
        ir->capacity = ir->capacity ? ir->capacity * 2 : 32;
        ir->items = xrealloc(ir->items, (size_t)ir->capacity * sizeof *ir->items);
    }
    IrInstr *instr = &ir->items[ir->count++];
    memset(instr, 0, sizeof *instr);
    instr->kind = kind;
    return instr;
}

static Operand new_temp(IrProgram *ir)
{
    Operand op = { .kind = OPERAND_TEMP, .temp = ++ir->temp_count };
    return op;
}

static int new_label(IrProgram *ir)
{
    return ++ir->label_count;
}

static Operand variable_operand(const char *name)
{
    Operand op = { .kind = OPERAND_VARIABLE, .name = name };
    return op;
}

static Operand number_operand(long long value)
{
    Operand op = { .kind = OPERAND_NUMBER, .number = value };
    return op;
}

static void emit_label(IrProgram *ir, int label)
{
    emit(ir, IR_LABEL)->label = label;
}

static void emit_goto(IrProgram *ir, int label)
{
    emit(ir, IR_GOTO)->label = label;
}

static void emit_if_false(IrProgram *ir, Operand condition, int label)
{
    IrInstr *instr = emit(ir, IR_IF_FALSE);
    instr->arg1 = condition;
    instr->label = label;
}

static void emit_copy(IrProgram *ir, Operand target, Operand value, RillType type)
{
    IrInstr *instr = emit(ir, IR_COPY);
    instr->result = target;
    instr->arg1 = value;
    instr->type = type;
}

/* ---------- Expressions ---------- */

static Operand gen_expr(IrProgram *ir, const Expr *expr);

/*
 * A number used where a decimal is needed gets an explicit conversion,
 * like `t1 = int_to_float(5)` in the notes. C does this silently; the
 * intermediate code shows it.
 */
static Operand widen(IrProgram *ir, Operand value, RillType from, RillType to)
{
    if (from != TYPE_NUMBER || to != TYPE_DECIMAL) return value;
    Operand result = new_temp(ir);
    IrInstr *instr = emit(ir, IR_TO_DECIMAL);
    instr->result = result;
    instr->arg1 = value;
    instr->type = TYPE_DECIMAL;
    return result;
}

static bool is_arithmetic(Operator op)
{
    return op == OP_ADD || op == OP_SUBTRACT || op == OP_MULTIPLY || op == OP_DIVIDE;
}

static bool is_comparison(Operator op)
{
    return op >= OP_EQUAL && op <= OP_GREATER_EQUAL;
}

/*
 * `and` / `or` only evaluate their right side when needed, so they become a
 * jump around the right side:
 *     t1 = left
 *     ifFalse t1 goto L1      (for `or`: if t1 goto L1)
 *     t1 = right
 * L1:
 */
static Operand gen_short_circuit(IrProgram *ir, const Expr *expr)
{
    Operand result = new_temp(ir);
    int done = new_label(ir);

    emit_copy(ir, result, gen_expr(ir, expr->as.binary.left), TYPE_FLAG);
    IrInstr *jump = emit(ir, expr->as.binary.op == OP_AND ? IR_IF_FALSE : IR_IF_TRUE);
    jump->arg1 = result;
    jump->label = done;
    emit_copy(ir, result, gen_expr(ir, expr->as.binary.right), TYPE_FLAG);
    emit_label(ir, done);
    return result;
}

static Operand gen_binary(IrProgram *ir, const Expr *expr)
{
    Operator op = expr->as.binary.op;
    if (op == OP_AND || op == OP_OR) return gen_short_circuit(ir, expr);

    const Expr *left_expr = expr->as.binary.left;
    const Expr *right_expr = expr->as.binary.right;
    Operand left = gen_expr(ir, left_expr);
    Operand right = gen_expr(ir, right_expr);

    /* Decide whether the operands must be decimals: decimal arithmetic, or a
     * comparison between a number and a decimal. Text `+` needs no change. */
    RillType operand_type = TYPE_UNKNOWN;
    if (is_arithmetic(op) && expr->type == TYPE_DECIMAL) {
        operand_type = TYPE_DECIMAL;
    } else if (is_comparison(op) &&
               (left_expr->type == TYPE_DECIMAL || right_expr->type == TYPE_DECIMAL)) {
        operand_type = TYPE_DECIMAL;
    }
    left = widen(ir, left, left_expr->type, operand_type);
    right = widen(ir, right, right_expr->type, operand_type);

    Operand result = new_temp(ir);
    IrInstr *instr = emit(ir, IR_BINARY);
    instr->op = op;
    instr->result = result;
    instr->arg1 = left;
    instr->arg2 = right;
    instr->type = expr->type;
    return result;
}

static Operand gen_expr(IrProgram *ir, const Expr *expr)
{
    Operand op = { .kind = OPERAND_NONE };
    switch (expr->kind) {
    case EXPR_NUMBER:   return number_operand(expr->as.number);
    case EXPR_DECIMAL:  op.kind = OPERAND_DECIMAL; op.decimal = expr->as.decimal; return op;
    case EXPR_TEXT:     op.kind = OPERAND_TEXT; op.name = expr->as.text; return op;
    case EXPR_FLAG:     op.kind = OPERAND_FLAG; op.flag = expr->as.flag; return op;
    case EXPR_VARIABLE: return variable_operand(expr->as.variable);
    case EXPR_UNARY: {
        Operand operand = gen_expr(ir, expr->as.unary.operand);
        Operand result = new_temp(ir);
        IrInstr *instr = emit(ir, IR_UNARY);
        instr->op = expr->as.unary.op;
        instr->result = result;
        instr->arg1 = operand;
        instr->type = expr->type;
        return result;
    }
    case EXPR_BINARY:
        return gen_binary(ir, expr);
    }
    return op;
}

/* ---------- Statements ---------- */

static void gen_block(IrProgram *ir, const Block *block, const LoopLabels *loop);

/* The value a `make` without `=` starts with (language.md section 3). */
static Operand default_value(RillType type)
{
    Operand op = { .kind = OPERAND_NUMBER };
    switch (type) {
    case TYPE_DECIMAL: op.kind = OPERAND_DECIMAL; op.decimal = 0.0; break;
    case TYPE_TEXT:    op.kind = OPERAND_TEXT; op.name = ""; break;
    case TYPE_FLAG:    op.kind = OPERAND_FLAG; op.flag = false; break;
    default:           break;
    }
    return op;
}

/* name = value, converting a number to a decimal if the variable needs it. */
static void gen_assign(IrProgram *ir, const char *name, RillType var_type, const Expr *value)
{
    Operand result = gen_expr(ir, value);
    result = widen(ir, result, value->type, var_type);
    emit_copy(ir, variable_operand(name), result, var_type);
}

static void gen_when(IrProgram *ir, const Stmt *stmt, const LoopLabels *loop)
{
    int end = new_label(ir);
    int count = stmt->as.when.branch_count;

    for (int i = 0; i < count; i++) {
        const WhenBranch *branch = &stmt->as.when.branches[i];
        int next = new_label(ir);
        emit_if_false(ir, gen_expr(ir, branch->condition), next);
        gen_block(ir, &branch->body, loop);
        /* After a branch runs, skip the remaining ones. The last branch with no
         * `otherwise` after it has nothing left to skip. */
        bool more_follow = i < count - 1 || stmt->as.when.has_otherwise;
        if (more_follow) emit_goto(ir, end);
        emit_label(ir, next);
    }
    if (stmt->as.when.has_otherwise) gen_block(ir, &stmt->as.when.otherwise_body, loop);
    emit_label(ir, end);
}

/*
 * repeat (when c) { body }:
 *     L1: t = c
 *         ifFalse t goto L2
 *         body                  (skip -> goto L1, break -> goto L2)
 *         goto L1
 *     L2:
 */
static void gen_repeat_while(IrProgram *ir, const Stmt *stmt)
{
    LoopLabels labels = { .continue_label = new_label(ir), .break_label = new_label(ir) };

    emit_label(ir, labels.continue_label);
    emit_if_false(ir, gen_expr(ir, stmt->as.repeat_while.condition), labels.break_label);
    gen_block(ir, &stmt->as.repeat_while.body, &labels);
    emit_goto(ir, labels.continue_label);
    emit_label(ir, labels.break_label);
}

/*
 * repeat (n as i) { body }:
 *         i = 1
 *     L1: t1 = i <= n
 *         ifFalse t1 goto L3
 *         body                  (skip -> goto L2, break -> goto L3)
 *     L2: t2 = i + 1
 *         i = t2
 *         goto L1
 *     L3:
 */
static void gen_repeat_count(IrProgram *ir, const Stmt *stmt)
{
    const char *counter_name = stmt->as.repeat_count.counter;
    Operand counter = variable_operand(counter_name);

    /* The count is worked out once, before the loop starts. A variable is
     * copied so that changing it inside the loop does not change the count. */
    Operand count = gen_expr(ir, stmt->as.repeat_count.count);
    if (count.kind == OPERAND_VARIABLE) {
        Operand copy = new_temp(ir);
        emit_copy(ir, copy, count, TYPE_NUMBER);
        count = copy;
    }

    int start = new_label(ir);
    LoopLabels labels = { .continue_label = new_label(ir), .break_label = new_label(ir) };

    emit_copy(ir, counter, number_operand(1), TYPE_NUMBER);
    emit_label(ir, start);

    Operand keep_going = new_temp(ir);
    IrInstr *test = emit(ir, IR_BINARY);
    test->op = OP_LESS_EQUAL;
    test->result = keep_going;
    test->arg1 = counter;
    test->arg2 = count;
    test->type = TYPE_FLAG;
    emit_if_false(ir, keep_going, labels.break_label);

    gen_block(ir, &stmt->as.repeat_count.body, &labels);

    emit_label(ir, labels.continue_label);
    Operand next = new_temp(ir);
    IrInstr *step = emit(ir, IR_BINARY);
    step->op = OP_ADD;
    step->result = next;
    step->arg1 = counter;
    step->arg2 = number_operand(1);
    step->type = TYPE_NUMBER;
    emit_copy(ir, counter, next, TYPE_NUMBER);
    emit_goto(ir, start);
    emit_label(ir, labels.break_label);
}

static void gen_stmt(IrProgram *ir, const Stmt *stmt, const LoopLabels *loop)
{
    switch (stmt->kind) {
    case STMT_MAKE:
        if (stmt->as.make.value) {
            gen_assign(ir, stmt->as.make.name, stmt->as.make.type, stmt->as.make.value);
        } else {
            emit_copy(ir, variable_operand(stmt->as.make.name),
                      default_value(stmt->as.make.type), stmt->as.make.type);
        }
        break;
    case STMT_SET:
        gen_assign(ir, stmt->as.set.name, stmt->as.set.var_type, stmt->as.set.value);
        break;
    case STMT_SHOW: {
        /* Work out the value first: its instructions must come before the print. */
        Operand value = gen_expr(ir, stmt->as.show.value);
        emit(ir, IR_PRINT)->arg1 = value;
        break;
    }
    case STMT_READ: {
        IrInstr *instr = emit(ir, IR_READ);
        instr->result = variable_operand(stmt->as.read.name);
        instr->type = stmt->as.read.var_type;
        break;
    }
    case STMT_WHEN:         gen_when(ir, stmt, loop); break;
    case STMT_REPEAT_WHILE: gen_repeat_while(ir, stmt); break;
    case STMT_REPEAT_COUNT: gen_repeat_count(ir, stmt); break;
    /* Semantic analysis guarantees break and skip are inside a loop. */
    case STMT_BREAK:        if (loop) emit_goto(ir, loop->break_label); break;
    case STMT_SKIP:         if (loop) emit_goto(ir, loop->continue_label); break;
    }
}

static void gen_block(IrProgram *ir, const Block *block, const LoopLabels *loop)
{
    for (int i = 0; i < block->count; i++) gen_stmt(ir, block->items[i], loop);
}

void ir_generate(const Program *program, IrProgram *out)
{
    memset(out, 0, sizeof *out);
    gen_block(out, &program->statements, NULL);
}

void ir_free(IrProgram *ir)
{
    free(ir->items);
    memset(ir, 0, sizeof *ir);
}

/* ---------- Printing ---------- */

/* Same format as `show` and `rill ast`: 15 digits, and 10.0 keeps its ".0". */
static void format_decimal(double value, char *buffer, size_t size)
{
    snprintf(buffer, size, "%.15g", value);
    if (strspn(buffer, "-0123456789") == strlen(buffer)) {
        size_t length = strlen(buffer);
        snprintf(buffer + length, size - length, ".0");
    }
}

/* Text in double quotes, with special characters written as escapes. */
static void format_text(const char *text, char *buffer, size_t size)
{
    size_t used = 0;
    buffer[used++] = '"';
    for (const char *c = text; *c && used + 4 < size; c++) {
        const char *escape = NULL;
        if (*c == '"') escape = "\\\"";
        else if (*c == '\\') escape = "\\\\";
        else if (*c == '\n') escape = "\\n";
        else if (*c == '\t') escape = "\\t";
        if (escape) {
            buffer[used++] = escape[0];
            buffer[used++] = escape[1];
        } else {
            buffer[used++] = *c;
        }
    }
    buffer[used++] = '"';
    buffer[used] = '\0';
}

static void format_operand(const Operand *op, char *buffer, size_t size)
{
    switch (op->kind) {
    case OPERAND_NONE:     snprintf(buffer, size, "%s", ""); break;
    case OPERAND_TEMP:     snprintf(buffer, size, "t%d", op->temp); break;
    case OPERAND_VARIABLE: snprintf(buffer, size, "%s", op->name); break;
    case OPERAND_NUMBER:   snprintf(buffer, size, "%lld", op->number); break;
    case OPERAND_DECIMAL:  format_decimal(op->decimal, buffer, size); break;
    case OPERAND_TEXT:     format_text(op->name, buffer, size); break;
    case OPERAND_FLAG:     snprintf(buffer, size, "%s", op->flag ? "true" : "false"); break;
    }
}

#define OPERAND_BUFFER 512

void ir_format_instr(const IrInstr *instr, char *buffer, size_t size)
{
    char result[OPERAND_BUFFER], arg1[OPERAND_BUFFER], arg2[OPERAND_BUFFER];
    format_operand(&instr->result, result, sizeof result);
    format_operand(&instr->arg1, arg1, sizeof arg1);
    format_operand(&instr->arg2, arg2, sizeof arg2);

    switch (instr->kind) {
    case IR_COPY:       snprintf(buffer, size, "%s = %s", result, arg1); break;
    case IR_BINARY:     snprintf(buffer, size, "%s = %s %s %s", result, arg1, operator_symbol(instr->op), arg2); break;
    case IR_UNARY:
        /* "-x" for minus, "not x" for not */
        snprintf(buffer, size, "%s = %s%s%s", result, operator_symbol(instr->op),
                 instr->op == OP_NOT ? " " : "", arg1);
        break;
    case IR_TO_DECIMAL: snprintf(buffer, size, "%s = int_to_float(%s)", result, arg1); break;
    case IR_LABEL:      snprintf(buffer, size, "L%d:", instr->label); break;
    case IR_GOTO:       snprintf(buffer, size, "goto L%d", instr->label); break;
    case IR_IF_FALSE:   snprintf(buffer, size, "ifFalse %s goto L%d", arg1, instr->label); break;
    case IR_IF_TRUE:    snprintf(buffer, size, "if %s goto L%d", arg1, instr->label); break;
    case IR_PRINT:      snprintf(buffer, size, "print %s", arg1); break;
    case IR_READ:       snprintf(buffer, size, "read %s", result); break;
    }
}

void ir_print(const IrProgram *ir, FILE *out)
{
    char line[3 * OPERAND_BUFFER];
    for (int i = 0; i < ir->count; i++) {
        ir_format_instr(&ir->items[i], line, sizeof line);
        /* Labels stand out at the left; instructions are indented under them. */
        bool label = ir->items[i].kind == IR_LABEL;
        fprintf(out, "%4d  %s%s\n", i + 1, label ? "" : "    ", line);
    }
}

/* The name in the quadruple table's "op" column. */
static const char *quadruple_op(const IrInstr *instr)
{
    switch (instr->kind) {
    case IR_COPY:       return "=";
    case IR_BINARY:     return operator_symbol(instr->op);
    case IR_UNARY:      return instr->op == OP_NEGATE ? "uminus" : "not";
    case IR_TO_DECIMAL: return "int_to_float";
    case IR_LABEL:      return "label";
    case IR_GOTO:       return "goto";
    case IR_IF_FALSE:   return "ifFalse";
    case IR_IF_TRUE:    return "if";
    case IR_PRINT:      return "print";
    case IR_READ:       return "read";
    }
    return "?";
}

void ir_print_quadruples(const IrProgram *ir, FILE *out)
{
    fprintf(out, "%-5s %-13s %-16s %-16s %s\n", "#", "OP", "ARG1", "ARG2", "RESULT");
    for (int i = 0; i < ir->count; i++) {
        const IrInstr *instr = &ir->items[i];
        char result[OPERAND_BUFFER], arg1[OPERAND_BUFFER], arg2[OPERAND_BUFFER];
        format_operand(&instr->arg1, arg1, sizeof arg1);
        format_operand(&instr->arg2, arg2, sizeof arg2);
        /* Jumps and labels keep their label in the result column. */
        if (instr->kind == IR_LABEL || instr->kind == IR_GOTO ||
            instr->kind == IR_IF_FALSE || instr->kind == IR_IF_TRUE) {
            snprintf(result, sizeof result, "L%d", instr->label);
        } else {
            format_operand(&instr->result, result, sizeof result);
        }
        fprintf(out, "%-5d %-13s %-16s %-16s %s\n", i + 1, quadruple_op(instr), arg1, arg2, result);
    }
}
