
#ifndef RULECAT_ANALYSIS_H
#define RULECAT_ANALYSIS_H

#include "types.h"

OperationClass* extract_pattern(ParsedOperation* ops, int op_count);
PatternModel* analyze_patterns(const char* filename);
int parse_rule_operations(const char* rule, ParsedOperation* ops, int max_ops);
int pattern_match(OperationClass* p1, int len1, OperationClass* p2, int len2);


OperationStats* find_global_op_stats(PatternModel* model, char op);
char generate_char_from_stats(CharParamStats* stats);
char generate_position_from_stats(PositionParamStats* stats);
char* build_rule_from_pattern(OpPattern* pattern, PatternModel* model);
char* build_random_operation(PatternModel* model);
char* transform_operation(ParsedOperation* target_op, PatternModel* model);
char* mutate_rule(const char* original_rule, int max_mutations, PatternModel* model);
char* transform_random_operation(const char* rule, ParsedOperation* parsed_ops,
                                         int op_count, PatternModel* model);

void print_model_statistics(PatternModel* model);
OperationStats* find_or_create_global_stats(PatternModel* model, char op);
void update_char_param_stats(CharParamStats* stats, char c);
void update_position_param_stats(PositionParamStats* stats, char pos_char);
void collect_operation_statistics(PatternModel* model, ParsedOperation* ops, int op_count);
void collect_pattern_operation_stats(OpPattern* pattern, ParsedOperation* ops, int op_count);

#endif
