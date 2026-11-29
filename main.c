#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <ctype.h>
#include <unistd.h>
#include <getopt.h>
#include "types.h"
#include "rule_ops.h"
#include "modelIO.h"
#include "rulecat.h"
#include "analysis.h"
#include "m_twist.h"

static int mutations_applied = 0;
static int same_rule(const char* a, const char* b);
static int mutations_by_type[4] = {0};


void print_usage(const char* prog_name) {
    printf("CsP proudly presents %s 1.2\n\n", prog_name);
    printf("Usage:\n");
    printf("  Train: %s -t <training.rules> [-m model_output_file]\n", prog_name);
    printf("  Generate: %s -g <mode> -n <count> [-m model_file] [-i input_file] [-x max_mutations]\n", prog_name);
    printf("\nOptions:\n");
    printf("  -t <file>     Train mode: analyze patterns from existing rule file\n");
    printf("  -g <mode>     Generation mode: mutate|model|guided\n");
    printf("  -n <count>    Number of rules to generate\n");
    printf("  -m <file>     Model file (default: patterns.model)\n");
    printf("  -i <file>     Input rule file (required for mutate/guided)\n");
    printf("  -x <num>      Max mutations per rule (1-10, default: 3)\n");
    printf("  -h            Show this help\n");
    printf("\nExamples:\n");
    printf("  %s -t rules.txt -m my.model \n\t(train a rule model from rules.txt, save it to my.model)\n", prog_name);
    printf("  %s -g model -n 100 -m my.model \n\t(generate 100 rules from my.model)\n", prog_name);
    printf("  %s -g mutate -n 50 -i rules.txt -x 3 \n\t (mutate rules form existing rules.txt file limiting the mutations to max of 3)\n", prog_name);
    printf("  %s -g guided -n 75 -m my.model -i rules.txt -x 2 \n\t(mutates rules from rules.txt, ensures they are somewhat similar to those from the model)\n", prog_name);
}


int main(int argc, char* argv[]) {
    int opt;
    int train_mode = 0;
    const char* training_file = NULL;
    const char* generation_mode = NULL;
    int rules_to_generate = 0;
    const char* model_file = "patterns.model";
    const char* input_file = NULL;
    int max_mutations = 3;
    init_op_lookup();


    while ((opt = getopt(argc, argv, "t:g:n:m:i:x:h")) != -1) {
        switch (opt) {
            case 't':
                train_mode = 1;
                training_file = optarg;
                break;
            case 'g':
                generation_mode = optarg;
                break;
            case 'n':
                rules_to_generate = atoi(optarg);
                break;
            case 'm':
                model_file = optarg;
                break;
            case 'i':
                input_file = optarg;
                break;
            case 'x':
                max_mutations = atoi(optarg);
                if (max_mutations < 1 || max_mutations > 10) {
                    fprintf(stderr, "Error: max_mutations must be between 1 and 10\n");
                    return 1;
                }
                break;
            case 'h':
                print_usage(argv[0]);
                return 0;
            case '?':
                fprintf(stderr, "Use -h for help\n");
                return 1;
        }
    }

    // Validate arguments
    if (train_mode && generation_mode) {
        fprintf(stderr, "Error: Cannot specify both training (-t) and generation (-g) modes\n");
        return 1;
    }

    if (!train_mode && !generation_mode) {
        print_usage(argv[0]);
        return 1;
    }

    if (train_mode) {
        if (!training_file) {
            fprintf(stderr, "Error: Training mode requires training file (-t)\n");
            return 1;
        }

        printf("# Training mode: analyzing patterns from %s\n", training_file);
        PatternModel* model = analyze_patterns(training_file);

        if (model) {
            save_model(model, model_file);
            printf("# Training complete! Model saved to: %s\n", model_file);
            printf("# Patterns: %d, Training rules: %d\n", model->pattern_count, model->total_rules);

            // Print detailed statistics
            print_model_statistics(model);

            free_model(model);
            return 0;
        } else {
            fprintf(stderr, "Error: Failed to analyze patterns from %s\n", training_file);
            return 1;
        }
    }

    // Handle generation mode
    if (!generation_mode) {
        fprintf(stderr, "Error: Must specify generation mode (-g)\n");
        return 1;
    }

    // Handle generation mode
    if (rules_to_generate <= 0) {
        fprintf(stderr, "Error: Must specify number of rules to generate (-n)\n");
        return 1;
    }

    // Determine generation mode
    GenerationMode mode;
    if (strcmp(generation_mode, "mutate") == 0) {
        mode = MODE_MUTATION;
        if (!input_file) {
            fprintf(stderr, "Error: mutate mode requires input file (-i)\n");
            return 1;
        }
    } else if (strcmp(generation_mode, "model") == 0) {
        mode = MODE_PATTERN_BASED;
        // No input file needed for pattern-based
    } else if (strcmp(generation_mode, "guided") == 0) {
        mode = MODE_PATTERN_GUIDED;
        if (!input_file) {
            fprintf(stderr, "Error: guided mode requires input file (-i)\n");
            return 1;
        }
    } else {
        fprintf(stderr, "Error: Invalid generation mode '%s'\n", generation_mode);
        fprintf(stderr, "Valid modes: mutate, model, guided\n");
        return 1;
    }

    // Initialize random seed, switch to MTwist later.
    srand((unsigned int)time(NULL));
    init_genrand((unsigned long)time(NULL));
    // Load model for pattern-based modes
    PatternModel* g_model = NULL;
    if (mode == MODE_PATTERN_BASED || mode == MODE_PATTERN_GUIDED) {
        g_model = load_model(model_file);
        if (!g_model) {
            fprintf(stderr, "Error: Cannot load pattern model from '%s'\n", model_file);
            fprintf(stderr, "Train a model first with: %s -t <training_file> -m %s\n",
                   argv[0], model_file);
            return 1;
        }
        printf("# Loaded model: %s (%d patterns)\n", model_file, g_model->pattern_count);
    }

    // Print generation info
    printf("# Generation mode: %s\n", generation_mode);
    printf("# Rules to generate: %d\n", rules_to_generate);
    if (input_file) {
        printf("# Input file: %s\n", input_file);
        printf("# Max mutations: %d\n", max_mutations);
    }
    printf("# Generated on: %s\n", ctime(&(time_t){time(NULL)}));
    printf("\n");

    int total_generated = 0;

    if (mode == MODE_PATTERN_BASED) {
        // Generate standalone rules from patterns
        for (int i = 0; i < rules_to_generate; i++) {
            char* new_rule = generate_from_pattern(g_model);
            if (new_rule && validate_rule(new_rule)) {
                printf("%s\n", new_rule);
                total_generated++;
            }
            if (new_rule) free(new_rule);
        }
    } else {
        // Process input file for mutation-based modes
        FILE* input_fp = fopen(input_file, "r");
        if (!input_fp) {
            fprintf(stderr, "Error: Cannot open input file '%s'\n", input_file);
            if (g_model) free_model(g_model);
            return 1;
        }

        char rule_buffer[MAX_RULE_LENGTH];
        int input_rule_count = 0;

        // Count the input rules that will be used: -n is shared among these
        // only, so a rejected input does not take a share it cannot fill
        while (fgets(rule_buffer, sizeof(rule_buffer), input_fp)) {
            rule_buffer[strcspn(rule_buffer, "\n")] = 0;
            if (strlen(rule_buffer) > 0 && rule_buffer[0] != '#' &&
                validate_rule(rule_buffer)) {
                input_rule_count++;
            }
        }
        rewind(input_fp);

        // Each input gets n / count rules, the first n % count one more,
        // plus whatever the inputs before it could not produce
        int share_base = input_rule_count > 0 ? rules_to_generate / input_rule_count : 0;
        int share_extra = input_rule_count > 0 ? rules_to_generate % input_rule_count : 0;
        int input_index = 0;
        int carry = 0;

        // Generate rules
        while (fgets(rule_buffer, sizeof(rule_buffer), input_fp) && total_generated < rules_to_generate) {
            rule_buffer[strcspn(rule_buffer, "\n")] = 0;
            if (strlen(rule_buffer) == 0 || rule_buffer[0] == '#') continue;

            if (!validate_rule(rule_buffer)) {
                fprintf(stderr, "# Warning: Invalid input rule: %s\n", rule_buffer);
                continue;
            }

            // Generate this input's share; a rejected mutation is retried,
            // up to 10 attempts per rule wanted, and any shortfall carries on
            int wanted = share_base + (input_index++ < share_extra) + carry;
            int produced = 0;
            for (int attempt = 0; produced < wanted && attempt < 10 * wanted &&
                 total_generated < rules_to_generate; attempt++) {
                char* new_rule = NULL;

            if (mode == MODE_MUTATION) {
                new_rule = mutate_rule(rule_buffer, max_mutations, NULL);
            } else if (mode == MODE_PATTERN_GUIDED) {
                new_rule = mutate_with_pattern_validation(rule_buffer, g_model, max_mutations);
            }

                // An output equal to its input is not a new rule: retry it
                if (new_rule && validate_rule(new_rule) && !same_rule(new_rule, rule_buffer)) {
                    printf("%s\n", new_rule);
                    total_generated++;
                    produced++;
                    mutations_applied++;
                }
                if (new_rule) free(new_rule);
            }
            carry = wanted - produced;
        }

        fclose(input_fp);
    }

    // Print statistics
    printf("\n# Generation complete!\n");
    printf("# Total rules generated: %d\n", total_generated);
    if (mode != MODE_PATTERN_BASED) {
        printf("# Total mutations applied: %d\n", mutations_applied);
    }

    if (g_model) free_model(g_model);
    return 0;
}



int matches_pattern(OperationClass* rule_pattern, int rule_len, PatternModel* model) {
    if (!model || !rule_pattern) return 1; // No model = accept all

    for (int i = 0; i < model->pattern_count; i++) {
        if (pattern_match(model->patterns[i].pattern, model->patterns[i].length, rule_pattern, rule_len)) {
            return 1;
        }
    }
    return 0;
}

// Pattern based generator
char* generate_from_pattern(PatternModel* model) {
    if (!model || model->pattern_count == 0) {
        return build_random_operation(model);
    }

    OpPattern* selected = select_pattern_by_probability(model);
    if (!selected) return build_random_operation(model);

    return build_rule_from_pattern(selected, model);
}

OpPattern* select_pattern_by_probability(PatternModel* model) {
    double r = genrand_real2();
    double cumulative = 0.0;

    for (int i = 0; i < model->pattern_count; i++) {
        cumulative += model->patterns[i].probability;
        if (r <= cumulative) {
            return &model->patterns[i];
        }
    }

    // Fallback to most common pattern
    int best_idx = 0;
    for (int i = 1; i < model->pattern_count; i++) {
        if (model->patterns[i].count > model->patterns[best_idx].count) {
            best_idx = i;
        }
    }
    return &model->patterns[best_idx];
}


//Pattern guided
char* mutate_with_pattern_validation(const char* original_rule, PatternModel* model, int max_mutations) {
    const int max_attempts = 30;
    const double tolerance = 0.7; // Adjust for percent threshold match

    for (int attempt = 0; attempt < max_attempts; attempt++) {
        char* candidate = mutate_rule(original_rule, max_mutations,model);
        if (!candidate) continue;

        ParsedOperation ops[64];
        int op_count = parse_rule_operations(candidate, ops, 64);
        OperationClass* pattern = extract_pattern(ops, op_count);

        if (pattern && fuzzy_pattern_match(pattern, op_count, model, tolerance)) {
            free(pattern);
            return candidate;
        }

        free(pattern);
        free(candidate);
    }

    // Fallback: return original mutation
    return mutate_rule(original_rule, max_mutations,model);
}

int fuzzy_pattern_match(OperationClass* rule_pattern, int rule_len, PatternModel* model, double tolerance) {
    if (!model) return 1; // No model = accept all

    int best_match_score = 0;

    for (int i = 0; i < model->pattern_count; i++) {
        int match_score = 0;
        int min_len = rule_len < model->patterns[i].length ? rule_len : model->patterns[i].length;

        // Count matching positions
        for (int j = 0; j < min_len; j++) {
            if (rule_pattern[j] == model->patterns[i].pattern[j]) {
                match_score++;
            }
        }

        if (match_score > best_match_score) {
            best_match_score = match_score;
        }
    }

    double similarity = (double)best_match_score / rule_len;
    return similarity >= tolerance;
}




char* add_random_operation(const char* rule, ParsedOperation* parsed_ops, int op_count, PatternModel* model) {
    if (!rule) return NULL;

    char* new_rule = malloc(MAX_RULE_LENGTH);
    if (!new_rule) return NULL;

    char* random_op = build_random_operation(model);
    if (!random_op) {
        free(new_rule);
        return NULL;
    }

    char new_op_char = random_op[0];

    if (op_count == 0) {
        if (new_op_char == 'X' || new_op_char == '4' || new_op_char == '6') {
            free(random_op);
            free(new_rule);
            return NULL;
        }
        strcpy(new_rule, random_op);
    } else {
        int insert_pos = genrand_int32() % (op_count + 1);

        if (!can_add_operation_at_position(parsed_ops, op_count, insert_pos, new_op_char)) {
            if (new_op_char == 'X' || new_op_char == '4' || new_op_char == '6') {
                free(random_op);
                random_op = malloc(8);
                if (!random_op) {
                    free(new_rule);
                    return NULL;
                }
                strcpy(random_op, "l");
                insert_pos = 0;
            } else {
                free(random_op);
                free(new_rule);
                return NULL;
            }
        }

        new_rule[0] = '\0';

        for (int i = 0; i < insert_pos; i++) {
            strcat(new_rule, parsed_ops[i].full_op);
        }

        strcat(new_rule, random_op);

        for (int i = insert_pos; i < op_count; i++) {
            strcat(new_rule, parsed_ops[i].full_op);
        }
    }

    free(random_op);

    if (!validate_rule(new_rule)) {
        free(new_rule);
        return NULL;
    }

    return new_rule;
}

char* remove_random_operation(const char* rule, ParsedOperation* parsed_ops, int op_count) {
    if (!rule || op_count == 0) {
        // No operations to remove, return copy
        char* new_rule = malloc(MAX_RULE_LENGTH);
        if (new_rule) {
            strncpy(new_rule, rule, MAX_RULE_LENGTH - 1);
            new_rule[MAX_RULE_LENGTH - 1] = '\0';
        }
        return new_rule;
    }

    char* new_rule = malloc(MAX_RULE_LENGTH);
    if (!new_rule) return NULL;

    // Choose a random operation to remove
    int remove_idx = genrand_int32() % op_count;

    new_rule[0] = '\0';

    // Add all operations except the one being removed
    for (int i = 0; i < op_count; i++) {
        if (i != remove_idx) {
            strcat(new_rule, parsed_ops[i].full_op);
        }
    }

    return new_rule;
}

char* replace_random_operation(const char* rule, ParsedOperation* parsed_ops, int op_count,PatternModel* model) {
    if (!rule || op_count == 0) {
        char* new_rule = malloc(MAX_RULE_LENGTH);
        if (new_rule) {
            strncpy(new_rule, rule, MAX_RULE_LENGTH - 1);
            new_rule[MAX_RULE_LENGTH - 1] = '\0';
        }
        return new_rule;
    }

    char* new_rule = malloc(MAX_RULE_LENGTH);
    if (!new_rule) return NULL;

    // Generate a replacement operation using enhanced method
    char* replacement_op = build_random_operation(NULL); // Pass model if available
    if (!replacement_op) {
        free(new_rule);
        return NULL;
    }

    char replacement_char = replacement_op[0];
    int replace_idx = genrand_int32() % op_count;

    if (replacement_char == 'X' || replacement_char == '4' || replacement_char == '6') {
        int has_memory = 0;
        for (int i = 0; i < replace_idx; i++) {
            if (parsed_ops[i].op_def && parsed_ops[i].op_def->op == 'M') {
                has_memory = 1;
                break;
            }
        }

        if (!has_memory) {
            free(replacement_op);
            replacement_op = malloc(8);
            if (!replacement_op) {
                free(new_rule);
                return NULL;
            }
            strcpy(replacement_op, "l");
        }
    }

    new_rule[0] = '\0';

    for (int i = 0; i < op_count; i++) {
        if (i == replace_idx) {
            strcat(new_rule, replacement_op);
        } else {
            strcat(new_rule, parsed_ops[i].full_op);
        }
    }

    free(replacement_op);
    return new_rule;
}

char* transform_random_operation(const char* rule, ParsedOperation* parsed_ops,
                                         int op_count, PatternModel* model) {
    if (!rule || op_count == 0) {
        char* new_rule = malloc(MAX_RULE_LENGTH);
        if (new_rule) {
            strncpy(new_rule, rule, MAX_RULE_LENGTH - 1);
            new_rule[MAX_RULE_LENGTH - 1] = '\0';
        }
        return new_rule;
    }

    char* new_rule = malloc(MAX_RULE_LENGTH);
    if (!new_rule) return NULL;

    int transform_idx = genrand_int32() % op_count;
    ParsedOperation* target_op = &parsed_ops[transform_idx];

    if (target_op->op_def->param_count == 0) {
        strncpy(new_rule, rule, MAX_RULE_LENGTH - 1);
        new_rule[MAX_RULE_LENGTH - 1] = '\0';
        return new_rule;
    }

    new_rule[0] = '\0';

    for (int i = 0; i < op_count; i++) {
        if (i == transform_idx) {
            char* transformed = transform_operation(target_op, model);
            if (transformed) {
                strcat(new_rule, transformed);
                free(transformed);
            } else {
                strcat(new_rule, parsed_ops[i].full_op);
            }
        } else {
            strcat(new_rule, parsed_ops[i].full_op);
        }
    }

    return new_rule;
}

char* mutate_rule(const char* original_rule, int max_mutations, PatternModel* model) {
    if (!original_rule || strlen(original_rule) == 0) {
        return NULL;
    }

    ParsedOperation parsed_ops[64];
    int op_count = parse_rule_operations(original_rule, parsed_ops, 64);

    if (op_count == 0) {
        char* rule = malloc(MAX_RULE_LENGTH);
        if (rule) {
            strncpy(rule, original_rule, MAX_RULE_LENGTH - 1);
            rule[MAX_RULE_LENGTH - 1] = '\0';
        }
        return rule;
    }

    int num_mutations = 1 + (genrand_int32() % max_mutations);

    char* rule = malloc(MAX_RULE_LENGTH);
    if (!rule) return NULL;
    strncpy(rule, original_rule, MAX_RULE_LENGTH - 1);
    rule[MAX_RULE_LENGTH - 1] = '\0';

    for (int i = 0; i < num_mutations; i++) {
        MutationType mutation_type = genrand_int32() % 4;
        char* new_rule = NULL;

        switch (mutation_type) {
            case MUTATION_ADD:
                new_rule = add_random_operation(rule, parsed_ops, op_count, model);
                break;
            case MUTATION_REMOVE:
                new_rule = remove_random_operation(rule, parsed_ops, op_count);
                break;
            case MUTATION_REPLACE:
                new_rule = replace_random_operation(rule, parsed_ops, op_count, model);
                break;
            case MUTATION_TRANSFORM:
                new_rule = transform_random_operation(rule, parsed_ops, op_count, model);
                break;
        }

        if (new_rule && strlen(new_rule) < MAX_RULE_LENGTH && validate_rule(new_rule)) {
            free(rule);
            rule = new_rule;

            mutations_applied++;
            mutations_by_type[mutation_type]++;
            op_count = parse_rule_operations(rule, parsed_ops, 64);
        } else {
            if (new_rule) free(new_rule);
        }
    }

    return rule;
}


int count_operations_in_rule(const char* rule) {
    if (!rule) return 0;

    ParsedOperation ops[64];
    return parse_rule_operations(rule, ops, 64);
}

char get_random_position_char(void) {
    return position_chars[genrand_int32() % strlen(position_chars)];
}

char get_random_char(void) {
    return common_chars[genrand_int32() % strlen(common_chars)];
}

char get_random_count_char(void) {
    return count_chars[genrand_int32() % strlen(count_chars)];
}

char get_parameter_char(ParameterType param_type) {
    switch (param_type) {
        case PARAM_POSITION:
            return get_random_position_char();
        case PARAM_CHAR:
            return get_random_char();
        case PARAM_COUNT:
            return get_random_count_char();
        case PARAM_NONE:
        default:
            return get_random_char(); // Fallback
    }
}

int operations_cancel_out(ParsedOperation* op1, ParsedOperation* op2) {
    if (!op1->op_def || !op2->op_def) return 0;

    char o1 = op1->op_def->op;
    char o2 = op2->op_def->op;

    // Append then delete last: $X ]
    if (o1 == '$' && o2 == ']') return 1;

    // Prepend then delete first: ^X [
    if (o1 == '^' && o2 == '[') return 1;


    // Insert then delete at same position: iNX DN
    if (o1 == 'i' && o2 == 'D') {
        if (op1->length >= 2 && op2->length >= 2) {
            if (op1->full_op[1] == op2->full_op[1]) return 1;
        }
    }

    // Delete then insert at same position: DN iNX (less wasteful but redundant)
    if (o1 == 'D' && o2 == 'i') {
        if (op1->length >= 2 && op2->length >= 2) {
            if (op1->full_op[1] == op2->full_op[1]) return 1;
        }
    }

    // Substitute same character: sXX
    if (o1 == 's' && op1->length >= 3) {
        if (op1->full_op[1] == op1->full_op[2]) return 1;
    }

    // Swap same position: *NN
    if (o1 == '*' && op1->length >= 3) {
        if (op1->full_op[1] == op1->full_op[2]) return 1;
    }

    return 0;
}

// Check if operation is redundant given previous operations
int is_redundant_operation(ParsedOperation* op, ParsedOperation* prev_ops, int prev_count) {
    if (!op->op_def || prev_count == 0) return 0;

    char current_op = op->op_def->op;

    // Check for repeated positional operations at same position
    if (current_op == 'T' || current_op == '.' || current_op == ',' ||
        current_op == '+' || current_op == '-' || current_op == 'L' ||
        current_op == 'R' || current_op == 'D' || current_op == 'o' ||
        current_op == 'i') {

        if (op->length < 2) return 0;
        char current_pos = op->full_op[1];

        // Look back for same operation at same position
        for (int i = prev_count - 1; i >= 0; i--) {
            if (!prev_ops[i].op_def) continue;

            char prev_op = prev_ops[i].op_def->op;

            // Same operation at same position
            if (prev_op == current_op && prev_ops[i].length >= 2) {
                if (prev_ops[i].full_op[1] == current_pos) {
                    // Toggle at same position twice = no-op
                    if (current_op == 'T') return 1;
                }
            }

            // Stop checking if we hit an operation that would change the word length/structure
            if (prev_op == '$' || prev_op == '^' || prev_op == '[' || prev_op == ']' ||
                prev_op == 'D' || prev_op == 'i' || prev_op == '\'' ||
                prev_op == 'd' || prev_op == 'p' || prev_op == 'z' || prev_op == 'Z') {
                break;
            }
        }
    }

    // Same command twice in a row: wasteful only for the idempotent ones
    // (l u c C E: the second does nothing) and the involutions (t r k K:
    // the pair cancels).  Any command in between can change the word, so
    // "r -0 r" is not a repeat; and d, q, f are neither ("dd" quadruples).
    if (strchr("lucCEtrkK", current_op)) {
        ParsedOperation* prev = &prev_ops[prev_count - 1];
        if (prev->op_def && prev->op_def->op == current_op) {
            return 1;
        }
    }

    return 0;
}

// Check for repeated operations that waste mutations
int has_repeated_idempotent_at_position(ParsedOperation* ops, int op_count) {
    for (int i = 0; i < op_count; i++) {
        if (!ops[i].op_def) continue;

        // Check for positional operations repeated at same position
        char op = ops[i].op_def->op;
        if (op == 'T' && ops[i].length >= 2) {
            char pos = ops[i].full_op[1];

            // Look for another T at same position
            for (int j = i + 1; j < op_count; j++) {
                if (!ops[j].op_def) continue;
                if (ops[j].op_def->op == 'T' && ops[j].length >= 2) {
                    if (ops[j].full_op[1] == pos) {
                        return 1; // T0...T0 = wasteful
                    }
                }
            }
        }

        // Check for substitute with same character: sXX
        if (op == 's' && ops[i].length >= 3) {
            if (ops[i].full_op[1] == ops[i].full_op[2]) {
                return 1;
            }
        }

        // Check for swap same position: *NN
        if (op == '*' && ops[i].length >= 3) {
            if (ops[i].full_op[1] == ops[i].full_op[2]) {
                return 1;
            }
        }
    }

    return 0;
}

// Main conflict detection function
int has_operation_conflict(ParsedOperation* ops, int op_count) {
    // One operation can still be a no-op on its own (sXX, *NN)
    if (op_count < 1) return 0;

    // Check for repeated idempotent/positional operations
    if (has_repeated_idempotent_at_position(ops, op_count)) {
        return 1;
    }

    // Check for canceling operations
    for (int i = 0; i < op_count - 1; i++) {
        if (!ops[i].op_def) continue;

        // Check immediate successor
        if (operations_cancel_out(&ops[i], &ops[i + 1])) {
            return 1;
        }

        // Check for redundancy with previous operations
        if (is_redundant_operation(&ops[i + 1], ops, i + 1)) {
            return 1;
        }
    }

    // Check last operation for self-conflicts
    if (ops[op_count - 1].op_def) {
        char op = ops[op_count - 1].op_def->op;
        ParsedOperation* last_op = &ops[op_count - 1];

        // sXX check
        if (op == 's' && last_op->length >= 3) {
            if (last_op->full_op[1] == last_op->full_op[2]) {
                return 1;
            }
        }

        // *NN check
        if (op == '*' && last_op->length >= 3) {
            if (last_op->full_op[1] == last_op->full_op[2]) {
                return 1;
            }
        }
    }

    return 0;
}
// Two rules are the same if they match with spaces ignored
static int same_rule(const char* a, const char* b) {
    for (;; a++, b++) {
        while (*a == ' ') a++;
        while (*b == ' ') b++;
        if (*a != *b) return 0;
        if (!*a) return 1;
    }
}

int validate_rule(const char* rule) {
    // A rule with no operations (empty, or only spaces) does nothing
    if (!rule || !rule[strspn(rule, " ")]) return 0;

    int rule_len = strlen(rule);
    int i = 0;

    while (i < rule_len) {
        if (rule[i] == ' ' || rule[i] == '"' || rule[i] == '`') {
            i++;
            continue;
        }

        RuleOperation* op = find_op_fast(rule[i]);
        if (!op) {
            return 0; // Unknown operation
        }

        // Check if we have enough characters for parameters
        if (i + op->param_count >= rule_len) {
            return 0; // Not enough parameters
        }

        i += 1 + op->param_count;
    }

    if (!validate_memory_constraints(rule)) {
        return 0; // Memory constraint violation
    }


    ParsedOperation ops[64];
    int op_count = parse_rule_operations(rule, ops, 64);
    if (has_operation_conflict(ops, op_count)) {
        return 0; // Has conflicting/wasteful operations
    }

    return 1; // Valid rule
}

int are_operations_compatible(char op1, char op2) {
    RuleOperation* rop1 = find_op_fast(op1);
    RuleOperation* rop2 = find_op_fast(op2);

    if (!rop1 || !rop2) return 1; // Unknown ops, assume compatible

    // Don't repeat idempotent operations
    if (rop1->class_type == OP_IDEMPOTENT && op1 == op2) {
        return 0;
    }

    // Some specific incompatibilities, may need to cast a wider net
    if ((op1 == 'l' && op2 == 'u') || (op1 == 'u' && op2 == 'l')) {
        return 0; // Conflicting case operations
    }

    if ((op1 == 'c' && op2 == 'C') || (op1 == 'C' && op2 == 'c')) {
        return 0; // Conflicting capitalization
    }

    return 1;
}

int validate_memory_constraints(const char* rule) {
    ParsedOperation ops[64];
    int op_count = parse_rule_operations(rule, ops, 64);

    int memory_initialized = 0;

    for (int i = 0; i < op_count; i++) {
        if (!ops[i].op_def) continue;

        char op_char = ops[i].op_def->op;

        if (op_char == 'M') {
            memory_initialized = 1;
        }
        else if ((op_char == 'X' || op_char == '4' || op_char == '6') && !memory_initialized) {
            return 0; // Invalid: memory operation without prior 'M'
        }
    }

    return 1;
}

int can_add_operation_at_position(ParsedOperation* ops, int op_count, int insert_pos, char new_op) {
    if (new_op == 'X' || new_op == '4' || new_op == '6') {
        for (int i = 0; i < insert_pos; i++) {
            if (ops[i].op_def && ops[i].op_def->op == 'M') {
                return 1;
            }
        }
        return 0;
    }
    return 1;
}
