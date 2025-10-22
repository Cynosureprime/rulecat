#include "types.h"
#include "analysis.h"
#include "stdio.h"
#include <stdlib.h>
#include <string.h>
#include "rule_ops.h"
#include <ctype.h>

OperationStats* find_or_create_global_stats(PatternModel* model, char op) {
    // Check if stats already exist
    for (int i = 0; i < model->global_op_stats_count; i++) {
        if (model->global_op_stats[i].op == op) {
            return &model->global_op_stats[i];
        }
    }

    // Need to create new entry - check capacity
    if (model->global_op_stats_count >= model->global_op_stats_capacity) {
        int new_capacity = model->global_op_stats_capacity * 2;
        OperationStats* new_stats = realloc(model->global_op_stats,
                                            sizeof(OperationStats) * new_capacity);
        if (!new_stats) return NULL;
        model->global_op_stats = new_stats;
        model->global_op_stats_capacity = new_capacity;
    }

    // Initialize new stats entry
    OperationStats* new_stat = &model->global_op_stats[model->global_op_stats_count];
    memset(new_stat, 0, sizeof(OperationStats));
    new_stat->op = op;
    model->global_op_stats_count++;

    return new_stat;
}

void update_char_param_stats(CharParamStats* stats, char c) {
    stats->total_count++;

    // Classify character type
    if (islower(c)) stats->type_counts[CHAR_LOWERCASE]++;
    else if (isupper(c)) stats->type_counts[CHAR_UPPERCASE]++;
    else if (isdigit(c)) stats->type_counts[CHAR_DIGIT]++;
    else if (c == ' ') stats->type_counts[CHAR_SPACE]++;
    else stats->type_counts[CHAR_SPECIAL]++;

    // Update top characters list
    int found = -1;
    for (int i = 0; i < stats->top_char_count; i++) {
        if (stats->top_chars[i] == c) {
            found = i;
            break;
        }
    }

    if (found >= 0) {
        stats->top_char_counts[found]++;
    } else if (stats->top_char_count < 20) {
        stats->top_chars[stats->top_char_count] = c;
        stats->top_char_counts[stats->top_char_count] = 1;
        stats->top_char_count++;
    }

    // Sort top chars by count (bubble sort - simple for small array)
    for (int i = 0; i < stats->top_char_count - 1; i++) {
        for (int j = i + 1; j < stats->top_char_count; j++) {
            if (stats->top_char_counts[j] > stats->top_char_counts[i]) {
                // Swap counts
                int temp_count = stats->top_char_counts[i];
                stats->top_char_counts[i] = stats->top_char_counts[j];
                stats->top_char_counts[j] = temp_count;
                // Swap chars
                char temp_char = stats->top_chars[i];
                stats->top_chars[i] = stats->top_chars[j];
                stats->top_chars[j] = temp_char;
            }
        }
    }
}

void update_position_param_stats(PositionParamStats* stats, char pos_char) {
    stats->total_count++;

    // Convert position character to index
    int idx = -1;
    if (pos_char >= '0' && pos_char <= '9')
        idx = pos_char - '0';
    else if (pos_char >= 'A' && pos_char <= 'Z')
        idx = 10 + (pos_char - 'A');
    else if (pos_char >= 'a' && pos_char <= 'z')
        idx = 36 + (pos_char - 'a');

    if (idx >= 0 && idx < MAX_POSITION_CHARS) {
        stats->position_counts[idx]++;

        // Update running average
        double old_avg = stats->avg_numeric_position;
        stats->avg_numeric_position =
            (old_avg * (stats->total_count - 1) + idx) / stats->total_count;
    }
}

void collect_operation_statistics(PatternModel* model, ParsedOperation* ops, int op_count) {
    for (int i = 0; i < op_count; i++) {
        if (!ops[i].op_def) continue;

        // Find or create global stats for this operation
        OperationStats* stats = find_or_create_global_stats(model, ops[i].op_def->op);
        if (!stats) continue;

        stats->occurrence_count++;

        // Collect parameter statistics
        for (int j = 0; j < ops[i].op_def->param_count; j++) {
            char param = ops[i].full_op[j + 1];

            if (ops[i].op_def->param_types[j] == PARAM_CHAR) {
                update_char_param_stats(&stats->char_params[j], param);
            } else if (ops[i].op_def->param_types[j] == PARAM_POSITION ||
                       ops[i].op_def->param_types[j] == PARAM_COUNT) {
                update_position_param_stats(&stats->pos_params[j], param);
            }
        }
    }
}

void collect_pattern_operation_stats(OpPattern* pattern, ParsedOperation* ops, int op_count) {
    if (!pattern->op_stats) {
        pattern->op_stats = calloc(pattern->length, sizeof(OperationStats));
        if (!pattern->op_stats) return;
    }

    for (int i = 0; i < op_count && i < pattern->length; i++) {
        if (!ops[i].op_def) continue;

        OperationStats* stats = &pattern->op_stats[i];

        // Set operation if first time
        if (stats->occurrence_count == 0) {
            stats->op = ops[i].op_def->op;
        }

        stats->occurrence_count++;

        // Collect parameter statistics for this position in pattern
        for (int j = 0; j < ops[i].op_def->param_count; j++) {
            char param = ops[i].full_op[j + 1];

            if (ops[i].op_def->param_types[j] == PARAM_CHAR) {
                update_char_param_stats(&stats->char_params[j], param);
            } else if (ops[i].op_def->param_types[j] == PARAM_POSITION ||
                       ops[i].op_def->param_types[j] == PARAM_COUNT) {
                update_position_param_stats(&stats->pos_params[j], param);
            }
        }
    }
}
PatternModel* analyze_patterns(const char* filename) {
    FILE* f = fopen(filename, "r");
    if (!f) return NULL;

    PatternModel* model = malloc(sizeof(PatternModel));
    int capacity = 5000;
    model->patterns = malloc(sizeof(OpPattern) * capacity);
    model->pattern_count = 0;
    model->total_rules = 0;

    // Initialize global operation statistics
    model->global_op_stats_capacity = 100;
    model->global_op_stats = calloc(model->global_op_stats_capacity, sizeof(OperationStats));
    model->global_op_stats_count = 0;

    init_op_lookup();

    char rule[MAX_RULE_LENGTH];
    while (fgets(rule, sizeof(rule), f)) {
        rule[strcspn(rule, "\n")] = 0;
        if (strlen(rule) == 0 || rule[0] == '#') continue;

        ParsedOperation ops[64];
        int op_count = parse_rule_operations(rule, ops, 64);
        if (op_count == 0) continue;

        // Collect global operation statistics for this rule
        collect_operation_statistics(model, ops, op_count);

        OperationClass* pattern = extract_pattern(ops, op_count);
        if (!pattern) continue;

        // Find existing pattern or create new
        int found = 0;
        for (int i = 0; i < model->pattern_count; i++) {
            if (pattern_match(model->patterns[i].pattern, model->patterns[i].length, pattern, op_count)) {
                model->patterns[i].count++;

                // Collect pattern-specific operation statistics
                collect_pattern_operation_stats(&model->patterns[i], ops, op_count);

                found = 1;
                free(pattern);
                break;
            }
        }

        if (!found) {
            // Check if we need to resize
            if (model->pattern_count >= capacity) {
                capacity *= 2;
                OpPattern* new_patterns = realloc(model->patterns, sizeof(OpPattern) * capacity);
                if (!new_patterns) {
                    fprintf(stderr, "Warning: Failed to allocate memory for %d patterns\n", capacity);
                    free(pattern);
                    break;
                }
                model->patterns = new_patterns;
                printf("# Expanded pattern storage to %d slots\n", capacity);
            }

            // Add new pattern
            model->patterns[model->pattern_count].pattern = pattern;
            model->patterns[model->pattern_count].length = op_count;
            model->patterns[model->pattern_count].count = 1;
            model->patterns[model->pattern_count].op_stats = NULL; // Will be allocated on first use

            // Collect initial pattern-specific stats
            collect_pattern_operation_stats(&model->patterns[model->pattern_count], ops, op_count);

            model->pattern_count++;
        }

        model->total_rules++;

        // Progress
        if (model->total_rules % 10000 == 0) {
            printf("# Processed %d rules, found %d unique patterns\n",
                   model->total_rules, model->pattern_count);
        }
    }

    // Calculate probabilities
    for (int i = 0; i < model->pattern_count; i++) {
        model->patterns[i].probability = (double)model->patterns[i].count / model->total_rules;
    }

    // Sort patterns by DESC
    for (int i = 0; i < model->pattern_count - 1; i++) {
        for (int j = i + 1; j < model->pattern_count; j++) {
            if (model->patterns[j].count > model->patterns[i].count) {
                OpPattern temp = model->patterns[i];
                model->patterns[i] = model->patterns[j];
                model->patterns[j] = temp;
            }
        }
    }

    fclose(f);
    return model;
}

OperationClass* extract_pattern(ParsedOperation* ops, int op_count) {
    OperationClass* pattern = malloc(sizeof(OperationClass) * op_count);
    if (!pattern) return NULL;

    for (int i = 0; i < op_count; i++) {
        if (ops[i].op_def) {
            pattern[i] = ops[i].op_def->class_type;
        } else {
            pattern[i] = OP_CONDITIONAL; // Default for unknown
        }
    }
    return pattern;
}


int parse_rule_operations(const char* rule, ParsedOperation* ops, int max_ops) {
    if (!rule || !ops) return 0;

    int rule_len = strlen(rule);
    int op_count = 0;
    int i = 0;

    while (i < rule_len && op_count < max_ops) {
        // Skip whitespace and quotes
        if (rule[i] == ' ' || rule[i] == '"' || rule[i] == '`') {
            i++;
            continue;
        }

        RuleOperation* op_def = find_op_fast(rule[i]);
        if (!op_def) {
            i++; // Skip unknown characters
            continue;
        }

        // Build the complete operation
        ops[op_count].full_op[0] = rule[i];
        ops[op_count].length = 1;
        ops[op_count].op_def = op_def;

        // Add parameters
        for (int j = 0; j < op_def->param_count && (i + 1 + j) < rule_len; j++) {
            ops[op_count].full_op[ops[op_count].length] = rule[i + 1 + j];
            ops[op_count].length++;
        }

        ops[op_count].full_op[ops[op_count].length] = '\0';

        i += ops[op_count].length;
        op_count++;
    }

    return op_count;
}


int pattern_match(OperationClass* p1, int len1, OperationClass* p2, int len2) {
    if (len1 != len2) return 0;
    for (int i = 0; i < len1; i++) {
        if (p1[i] != p2[i]) return 0;
    }
    return 1;
}

RuleOperation* find_operation(char op) {
    for (int i = 0; rule_ops[i].op != 0; i++) {
        if (rule_ops[i].op == op) {
            return &rule_ops[i];
        }
    }
    return NULL;
}

