
#ifndef RULECAT_OPS_H
#define RULECAT_OPS_H

#include "types.h"
#include <stdlib.h>

static RuleOperation rule_ops[] = {
    // Single character operations - idempotent (no parameters)
    {'l', 0, {PARAM_NONE}, OP_IDEMPOTENT, 1, "lowercase all"},
    {'u', 0, {PARAM_NONE}, OP_IDEMPOTENT, 1, "uppercase all"},
    {'c', 0, {PARAM_NONE}, OP_IDEMPOTENT, 1, "capitalize first"},
    {'C', 0, {PARAM_NONE}, OP_IDEMPOTENT, 1, "lowercase first"},
    {'t', 0, {PARAM_NONE}, OP_IDEMPOTENT, 1, "toggle case"},
    {'r', 0, {PARAM_NONE}, OP_IDEMPOTENT, 1, "reverse"},
    {'f', 0, {PARAM_NONE}, OP_IDEMPOTENT, 1, "reflect"},
    {'E', 0, {PARAM_NONE}, OP_IDEMPOTENT, 1, "title case"},
    {'d', 0, {PARAM_NONE}, OP_IDEMPOTENT, 1, "duplicate word"},
    {'q', 0, {PARAM_NONE}, OP_IDEMPOTENT, 1, "duplicate all chars"},
    {'k', 0, {PARAM_NONE}, OP_IDEMPOTENT, 1, "swap front"},
    {'K', 0, {PARAM_NONE}, OP_IDEMPOTENT, 1, "swap back"},


    /*
    {'M', 0, {PARAM_NONE}, OP_CONDITIONAL, 2, "memorize"},
    {'4', 0, {PARAM_NONE}, OP_CONDITIONAL, 2, "append memory"},
    {'6', 0, {PARAM_NONE}, OP_CONDITIONAL, 2, "prepend memory"},
    */

    // Destructive operations (no parameters)
    {']', 0, {PARAM_NONE}, OP_DESTRUCTIVE, 8, "delete last"},
    {'[', 0, {PARAM_NONE}, OP_DESTRUCTIVE, 8, "delete first"},

    // Selective destructive
    {'@', 1, {PARAM_CHAR}, OP_DESTRUCTIVE_S, 4, "purge char"},

    // Operations with character parameter
    {'$', 1, {PARAM_CHAR}, OP_CUMULATIVE, 12, "append char"},
    {'^', 1, {PARAM_CHAR}, OP_CUMULATIVE, 12, "prepend char"},
    {'{', 0, {PARAM_NONE}, OP_CUMULATIVE, 4, "rotate left"},
    {'}', 0, {PARAM_NONE}, OP_CUMULATIVE, 4, "rotate right"},
    {'p', 1, {PARAM_COUNT}, OP_CUMULATIVE, 6, "duplicate word N times"},

    // Cumulative positional desctuction
    {'D', 1, {PARAM_POSITION}, OP_CUMULATIVE_D, 2, "delete at position"},

    // Operations with position parameter
    {'T', 1, {PARAM_POSITION}, OP_POSITIONAL, 6, "toggle at position"},
    {'.', 1, {PARAM_POSITION}, OP_POSITIONAL, 4, "replace char at N p1"},
    {',', 1, {PARAM_POSITION}, OP_POSITIONAL, 4, "replace char at N m1"},
    {'+', 1, {PARAM_POSITION}, OP_POSITIONAL, 4, "ascii up"},
    {'-', 1, {PARAM_POSITION}, OP_POSITIONAL, 4, "ascii down"},
    {'L', 1, {PARAM_POSITION}, OP_POSITIONAL, 4, "bitwise left"},
    {'R', 1, {PARAM_POSITION}, OP_POSITIONAL, 4, "bitwise right"},

    // Positional destructive
    {'\'', 1, {PARAM_POSITION}, OP_POSITIONAL_D, 2, "truncate at"},

    // Operations with count parameter
    {'z', 1, {PARAM_COUNT}, OP_POSITIONAL_I, 6, "duplicate first N times"},
    {'Z', 1, {PARAM_COUNT}, OP_POSITIONAL_I, 6, "duplicate last N times"},

    {'y', 1, {PARAM_COUNT}, OP_POSITIONAL_I, 4, "clone block forward"},
    {'Y', 1, {PARAM_COUNT}, OP_POSITIONAL_I, 4, "clone block reverse"},

    /*
    {'!', 1, {PARAM_CHAR}, OP_CONDITIONAL, 2, "reject if contains"},
    {'/', 1, {PARAM_CHAR}, OP_CONDITIONAL, 2, "reject if not contains"},
    {'(', 1, {PARAM_CHAR}, OP_CONDITIONAL, 2, "reject unless starts"},
    {')', 1, {PARAM_CHAR}, OP_CONDITIONAL, 2, "reject unless ends"},
    {'<', 1, {PARAM_COUNT}, OP_CONDITIONAL, 2, "reject if greater"},
    {'>', 1, {PARAM_COUNT}, OP_CONDITIONAL, 2, "reject if less"},
    {'%', 2, {PARAM_COUNT, PARAM_CHAR}, OP_CONDITIONAL, 2, "reject unless N instances"},
    {'Q', 0, {PARAM_NONE}, OP_CONDITIONAL, 2, "reject if memory matches"},
    {'=', 2, {PARAM_POSITION, PARAM_CHAR}, OP_CONDITIONAL, 2, "reject unless char at pos"},
    {'X', 3, {PARAM_POSITION, PARAM_POSITION, PARAM_POSITION}, OP_CONDITIONAL, 2, "extract memory"},
    */

    // Operations with position + character parameters
    {'i', 2, {PARAM_POSITION, PARAM_CHAR}, OP_POSITIONAL, 6, "insert char at position"},
    {'o', 2, {PARAM_POSITION, PARAM_CHAR}, OP_POSITIONAL, 6, "overwrite at position"},


    // Operations with character + character parameters
    {'s', 2, {PARAM_CHAR, PARAM_CHAR}, OP_POSITIONAL, 6, "substitute chars"},

    // Operations with position + position parameters
    {'*', 2, {PARAM_POSITION, PARAM_POSITION}, OP_POSITIONAL, 4, "swap chars"},



    // Memory operations with position parameters
    /*
    {'I', 1, {PARAM_POSITION}, OP_CONDITIONAL, 2, "insert memory at pos"},
    {'P', 1, {PARAM_POSITION}, OP_CONDITIONAL, 2, "overwrite with memory"},
    {'m', 2, {PARAM_POSITION, PARAM_COUNT}, OP_CONDITIONAL, 2, "copy block to memory"},
    {'v', 2, {PARAM_POSITION, PARAM_COUNT}, OP_CONDITIONAL, 2, "cut block to memory"},
    */

    // Special operations

    {0, 0, {PARAM_NONE}, OP_CONDITIONAL, 0, NULL} // Terminator
};

static RuleOperation* op_lookup[256] = {0};

static inline void init_op_lookup(void) {
    static int initialized = 0;
    if (initialized) return;

    for (int i = 0; rule_ops[i].op != 0; i++) {
        op_lookup[(unsigned char)rule_ops[i].op] = &rule_ops[i];
    }
    initialized = 1;
}

static inline RuleOperation* find_op_fast(char op) {
    return op_lookup[(unsigned char)op];
}
#endif
