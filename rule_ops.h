
#ifndef RULECAT_OPS_H
#define RULECAT_OPS_H

#include "types.h"
#include <stdlib.h>

extern RuleOperation rule_ops[];
extern RuleOperation* op_lookup[256];
void init_op_lookup(void);

static inline RuleOperation* find_op_fast(char op) {
    return op_lookup[(unsigned char)op];
}
#endif
