
#ifndef RULECAT_H
#define RULECAT_H

static const char position_chars[] = "0123456789ABCDEFGHIJKLMNOPQ";
static const char common_chars[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789!@#$%^&*()_-+=[]{}|\\:;\"'<>,.?/~`";
static const char count_chars[] = "0123456789ABCDEFGHIJKLMNOPQ";

PatternModel* analyze_patterns(const char* filename);
int matches_pattern(OperationClass* rule_pattern, int rule_len, PatternModel* model);
char* generate_from_pattern(PatternModel* model);
char* mutate_with_pattern_validation(const char* original_rule, PatternModel* model, int max_mutations);
OperationClass* extract_pattern(ParsedOperation* ops, int op_count);
OpPattern* select_pattern_by_probability(PatternModel* model);
int pattern_match(OperationClass* p1, int len1, OperationClass* p2, int len2);
int fuzzy_pattern_match(OperationClass* rule_pattern, int rule_len, PatternModel* model, double tolerance);

int validate_rule(const char* rule);
int parse_rule_operations(const char* rule, ParsedOperation* ops, int max_ops);
int count_operations_in_rule(const char* rule);

//char* add_random_operation(const char* rule, ParsedOperation* parsed_ops, int op_count);
char* mutate_rule(const char* original_rule, int max_mutations, PatternModel* model);
char* add_random_operation(const char* rule, ParsedOperation* parsed_ops, int op_count, PatternModel* model);
char* remove_random_operation(const char* rule, ParsedOperation* parsed_ops, int op_count);
char* replace_random_operation(const char* rule, ParsedOperation* parsed_ops, int op_count, PatternModel* model);
int are_operations_compatible(char op1, char op2);
char get_random_position_char(void);
char get_random_char(void);
char get_random_count_char(void);
char get_parameter_char(ParameterType param_type);

void print_mutation_stats(void);
int can_add_operation_at_position(ParsedOperation* ops, int op_count, int insert_pos, char new_op);
int validate_memory_constraints(const char* rule);
int operations_cancel_out(ParsedOperation* op1, ParsedOperation* op2);

#endif
