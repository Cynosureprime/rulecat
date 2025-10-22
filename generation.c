

#include "types.h"
#include "rulecat.h"
#include "rule_ops.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "m_twist.h"

// Find global stats for an operation
OperationStats* find_global_op_stats(PatternModel* model, char op) {
    for (int i = 0; i < model->global_op_stats_count; i++) {
        if (model->global_op_stats[i].op == op) {
            return &model->global_op_stats[i];
        }
    }
    return NULL;
}

// Generate a character parameter based on learned statistics
char generate_char_from_stats(CharParamStats* stats) {
    if (stats->total_count == 0) {
        return get_random_char(); // Fallback
    }

    // 70% of the time, use the learned distribution
    if ((genrand_int32() % 100) < 70) {
        // Choose from top characters based on their frequency
        int total = 0;
        for (int i = 0; i < stats->top_char_count && i < 10; i++) {
            total += stats->top_char_counts[i];
        }

        if (total > 0) {
            int r = genrand_int32() % total;
            int cumulative = 0;

            for (int i = 0; i < stats->top_char_count && i < 10; i++) {
                cumulative += stats->top_char_counts[i];
                if (r < cumulative) {
                    return stats->top_chars[i];
                }
            }
        }
    }

    // 30% of the time, generate based on character type distribution
    int total_types = 0;
    for (int i = 0; i < CHAR_TYPE_COUNT; i++) {
        total_types += stats->type_counts[i];
    }

    if (total_types > 0) {
        int r = genrand_int32() % total_types;
        int cumulative = 0;

        for (int i = 0; i < CHAR_TYPE_COUNT; i++) {
            cumulative += stats->type_counts[i];
            if (r < cumulative) {
                // Generate a character of this type
                switch (i) {
                    case CHAR_LOWERCASE:
                        return 'a' + (genrand_int32() % 26);
                    case CHAR_UPPERCASE:
                        return 'A' + (genrand_int32() % 26);
                    case CHAR_DIGIT:
                        return '0' + (genrand_int32() % 10);
                    case CHAR_SPECIAL: {
                        const char specials[] = "!@#$%^&*()_-+=[]{}|\\:;\"'<>,.?/~`";
                        return specials[genrand_int32() % strlen(specials)];
                    }
                    case CHAR_SPACE:
                        return ' ';
                }
            }
        }
    }

    return get_random_char(); // Final fallback
}

char generate_position_from_stats(PositionParamStats* stats) {
    if (stats->total_count == 0) {
        return get_random_position_char(); // Fallback
    }

    // 80% of the time, use the learned distribution
    if ((genrand_int32() % 100) < 80) {
        int total = stats->total_count;
        int r = genrand_int32() % total;
        int cumulative = 0;

        for (int i = 0; i < MAX_POSITION_CHARS; i++) {
            cumulative += stats->position_counts[i];
            if (r < cumulative) {
                // Convert index back to position character
                if (i < 10) return '0' + i;
                if (i < 36) return 'A' + (i - 10);
                return 'a' + (i - 36);
            }
        }
    }

    // 20% of the time, sample around the average position
    int avg_pos = (int)stats->avg_numeric_position;
    int variance = 3;
    int pos = avg_pos + (genrand_int32() % (variance * 2 + 1)) - variance;

    if (pos < 0) pos = 0;
    if (pos >= MAX_POSITION_CHARS) pos = MAX_POSITION_CHARS - 1;

    if (pos < 10) return '0' + pos;
    if (pos < 36) return 'A' + (pos - 10);
    return 'a' + (pos - 36);
}


char* build_rule_from_pattern(OpPattern* pattern, PatternModel* model) {
    char* rule = malloc(MAX_RULE_LENGTH);
    if (!rule) return NULL;

    rule[0] = '\0';
    int pos = 0;
    for (int i = 0; i < pattern->length; i++) {
        // Find operations matching this class
        RuleOperation* candidates[50];
        int candidate_count = 0;

        for (int j = 0; rule_ops[j].op != 0 && candidate_count < 50; j++) {
            if (rule_ops[j].class_type == pattern->pattern[i]) {
                candidates[candidate_count++] = &rule_ops[j];
            }
        }

        if (candidate_count == 0) continue;

        // Weight selection based on pattern-specific stats if available
        RuleOperation* selected = NULL;

        // Try to use learned operation frequencies
        if (pattern->op_stats && pattern->op_stats[i].occurrence_count > 0) {
            // Find matching candidate with highest occurrence
            for (int j = 0; j < candidate_count; j++) {
                if (candidates[j]->op == pattern->op_stats[i].op) {
                    selected = candidates[j];
                    break;
                }
            }
        }

        // Fallback to random selection
        if (!selected) {
            selected = candidates[genrand_int32() % candidate_count];
        }

        // Build operation string with statistics-based parameters
       char op_str[8];
        op_str[0] = selected->op;

    // Get stats for this operation
    OperationStats* op_stats = NULL;
    if (pattern->op_stats && i < pattern->length) {
        op_stats = &pattern->op_stats[i];
    } else {
        op_stats = find_global_op_stats(model, selected->op);
    }

    // Generate parameters, checking for conflicts
    int attempts = 0;
    int valid_params = 0;
    while (attempts < 10 && !valid_params) {
        valid_params = 1;

        for (int k = 0; k < selected->param_count; k++) {
            char param_char;

            if (op_stats) {
                switch (selected->param_types[k]) {
                    case PARAM_CHAR:
                        param_char = generate_char_from_stats(&op_stats->char_params[k]);
                        break;
                    case PARAM_POSITION:
                    case PARAM_COUNT:
                        param_char = generate_position_from_stats(&op_stats->pos_params[k]);
                        break;
                    default:
                        param_char = get_parameter_char(selected->param_types[k]);
                }
            } else {
                param_char = get_parameter_char(selected->param_types[k]);
            }

            op_str[k + 1] = param_char;
        }
        op_str[selected->param_count + 1] = '\0';

        // Check for self-conflicts (sXX, *NN)
        if (selected->op == 's' && selected->param_count >= 2) {
            if (op_str[1] == op_str[2]) {
                valid_params = 0;
                attempts++;
                continue;
            }
        }
        if (selected->op == '*' && selected->param_count >= 2) {
            if (op_str[1] == op_str[2]) {
                valid_params = 0;
                attempts++;
                continue;
            }
        }

        // Check conflict with previous operation in rule
        if (i > 0 && strlen(rule) > 0) {
            ParsedOperation temp_ops[64];
            int temp_count = parse_rule_operations(rule, temp_ops, 64);

            ParsedOperation new_op;
            strcpy(new_op.full_op, op_str);
            new_op.length = strlen(op_str);
            new_op.op_def = selected;

            if (temp_count > 0 && operations_cancel_out(&temp_ops[temp_count - 1], &new_op)) {
                valid_params = 0;
                attempts++;
                continue;
            }
        }
    }

        if (valid_params) {
            int op_len = strlen(op_str);
            if (pos + op_len < MAX_RULE_LENGTH) {
                memcpy(rule + pos, op_str, op_len);
                pos += op_len;
                rule[pos] = '\0';
            }
        }
    }

    return rule;
}


char* build_random_operation(PatternModel* model) {
    // Find a random operation to generate
    int op_count = 0;
    while (rule_ops[op_count].op != 0) op_count++;

    RuleOperation* selected_op = &rule_ops[genrand_int32() % op_count];

    char* op_string = malloc(8);
    if (!op_string) return NULL;

    op_string[0] = selected_op->op;

    // Try to get global stats for this operation
    OperationStats* stats = model ? find_global_op_stats(model, selected_op->op) : NULL;

    // Add parameters based on learned statistics or types
    for (int i = 0; i < selected_op->param_count; i++) {
        char param_char;

        if (stats) {
            switch (selected_op->param_types[i]) {
                case PARAM_CHAR:
                    param_char = generate_char_from_stats(&stats->char_params[i]);
                    break;
                case PARAM_POSITION:
                case PARAM_COUNT:
                    param_char = generate_position_from_stats(&stats->pos_params[i]);
                    break;
                default:
                    param_char = get_parameter_char(selected_op->param_types[i]);
            }
        } else {
            param_char = get_parameter_char(selected_op->param_types[i]);
        }

        op_string[i + 1] = param_char;
    }

    op_string[selected_op->param_count + 1] = '\0';

    return op_string;
}

// Enhanced transform operation that uses learned parameter distributions
char* transform_operation(ParsedOperation* target_op, PatternModel* model) {
    if (target_op->op_def->param_count == 0) {
        return NULL; // Can't transform
    }

    char* transformed_op = malloc(8);
    if (!transformed_op) return NULL;

    transformed_op[0] = target_op->op_def->op;

    // Get statistics for this operation
    OperationStats* stats = model ? find_global_op_stats(model, target_op->op_def->op) : NULL;

    // Generate new parameters based on learned distributions
    for (int j = 0; j < target_op->op_def->param_count; j++) {
        char new_param;

        if (stats) {
            switch (target_op->op_def->param_types[j]) {
                case PARAM_CHAR:
                    new_param = generate_char_from_stats(&stats->char_params[j]);
                    break;
                case PARAM_POSITION:
                case PARAM_COUNT:
                    new_param = generate_position_from_stats(&stats->pos_params[j]);
                    break;
                default:
                    new_param = get_parameter_char(target_op->op_def->param_types[j]);
            }
        } else {
            new_param = get_parameter_char(target_op->op_def->param_types[j]);
        }

        transformed_op[j + 1] = new_param;
    }
    transformed_op[target_op->op_def->param_count + 1] = '\0';

    return transformed_op;
}

// Print detailed statistics report
void print_model_statistics(PatternModel* model) {
    printf("\n# === MODEL STATISTICS ===\n");
    printf("# Total rules analyzed: %d\n", model->total_rules);
    printf("# Unique patterns found: %d\n", model->pattern_count);
    printf("# Global operation types tracked: %d\n\n", model->global_op_stats_count);

    printf("# === GLOBAL OPERATION STATISTICS ===\n");
    for (int i = 0; i < model->global_op_stats_count && i < 15; i++) {
        OperationStats* stats = &model->global_op_stats[i];
        printf("# Operation '%c': %d occurrences\n", stats->op, stats->occurrence_count);

        RuleOperation* op_def = find_op_fast(stats->op);
        if (!op_def) continue;

        for (int j = 0; j < op_def->param_count; j++) {
            if (op_def->param_types[j] == PARAM_CHAR && stats->char_params[j].total_count > 0) {
                printf("#   Param %d (char): ", j + 1);
                printf("Lower=%.1f%% Upper=%.1f%% Digit=%.1f%% Special=%.1f%%",
                    100.0 * stats->char_params[j].type_counts[CHAR_LOWERCASE] / stats->char_params[j].total_count,
                    100.0 * stats->char_params[j].type_counts[CHAR_UPPERCASE] / stats->char_params[j].total_count,
                    100.0 * stats->char_params[j].type_counts[CHAR_DIGIT] / stats->char_params[j].total_count,
                    100.0 * stats->char_params[j].type_counts[CHAR_SPECIAL] / stats->char_params[j].total_count);

                printf(" | Top 5: ");
                for (int k = 0; k < 5 && k < stats->char_params[j].top_char_count; k++) {
                    printf("'%c'(%d) ", stats->char_params[j].top_chars[k],
                           stats->char_params[j].top_char_counts[k]);
                }
                printf("\n");
            }
            else if ((op_def->param_types[j] == PARAM_POSITION || op_def->param_types[j] == PARAM_COUNT)
                     && stats->pos_params[j].total_count > 0) {
                printf("#   Param %d (pos): Avg=%.2f | Top 5: ",
                    j + 1, stats->pos_params[j].avg_numeric_position);

                // Find top 5 positions
                int top_indices[5] = {-1, -1, -1, -1, -1};
                int top_counts[5] = {0, 0, 0, 0, 0};

                for (int p = 0; p < MAX_POSITION_CHARS; p++) {
                    if (stats->pos_params[j].position_counts[p] > 0) {
                        for (int k = 0; k < 5; k++) {
                            if (stats->pos_params[j].position_counts[p] > top_counts[k]) {
                                // Shift down
                                for (int m = 4; m > k; m--) {
                                    top_counts[m] = top_counts[m-1];
                                    top_indices[m] = top_indices[m-1];
                                }
                                top_counts[k] = stats->pos_params[j].position_counts[p];
                                top_indices[k] = p;
                                break;
                            }
                        }
                    }
                }

                for (int k = 0; k < 5 && top_indices[k] >= 0; k++) {
                    char pos_char;
                    if (top_indices[k] < 10) pos_char = '0' + top_indices[k];
                    else if (top_indices[k] < 36) pos_char = 'A' + (top_indices[k] - 10);
                    else pos_char = 'a' + (top_indices[k] - 36);
                    printf("'%c'(%d) ", pos_char, top_counts[k]);
                }
                printf("\n");
            }
        }
    }

    printf("\n# === TOP 10 PATTERN DETAILS ===\n");
    for (int i = 0; i < 10 && i < model->pattern_count; i++) {
        printf("# Pattern %d (%.2f%%, %d rules): ",
               i + 1, model->patterns[i].probability * 100, model->patterns[i].count);

        const char* class_names[] = {"IDEM", "CUMUL", "DESTR", "POSIT", "COND",
                                      "DESTRS", "CUMULD", "POSITD", "POSITI"};
        for (int j = 0; j < model->patterns[i].length; j++) {
            printf("%s ", class_names[model->patterns[i].pattern[j]]);
        }
        printf("\n");

        // Show most common operations in this pattern
        if (model->patterns[i].op_stats) {
            printf("#   Ops: ");
            for (int j = 0; j < model->patterns[i].length && j < 8; j++) {
                printf("'%c'(%d) ", model->patterns[i].op_stats[j].op,
                       model->patterns[i].op_stats[j].occurrence_count);
            }
            printf("\n");
        }
    }
}
