/*
 * C code generation.
 * Contract: codegen/codegen.h. Rill-to-C mapping: compiler/instructions.md.
 * Runtime helpers available to generated code: runtime/rill_runtime.h.
 *
 * TODO(codegen): replace this stub.
 */
#include "codegen/codegen.h"
#include "utils/errors.h"

bool codegen_program(const Program *program, FILE *out)
{
    (void)program;
    (void)out;
    error_general("code generation is not implemented yet");
    return false;
}
