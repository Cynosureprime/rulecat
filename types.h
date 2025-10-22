#ifndef RULECAT_TYPES_H
#define RULECAT_TYPES_H

#define MAX_RULE_LENGTH 256
#define MAX_RULES 10000
#define MAX_POSITION_CHARS 62

typedef enum {
    OP_IDEMPOTENT,
    OP_CUMULATIVE,
    OP_DESTRUCTIVE,
    OP_POSITIONAL,
    OP_CONDITIONAL,
    OP_DESTRUCTIVE_S,
    OP_CUMULATIVE_D,
    OP_POSITIONAL_D,
    OP_POSITIONAL_I
} OperationClass;

typedef enum {
    MUTATION_ADD,
    MUTATION_REMOVE,
    MUTATION_REPLACE,
    MUTATION_TRANSFORM
} MutationType;

typedef enum {
    PARAM_NONE,
    PARAM_POSITION,
    PARAM_CHAR,
    PARAM_COUNT
} ParameterType;

typedef enum {
    CHAR_LOWERCASE,
    CHAR_UPPERCASE,
    CHAR_DIGIT,
    CHAR_SPECIAL,
    CHAR_SPACE,
    CHAR_TYPE_COUNT
} CharacterType;

// Statistics for character parameters
typedef struct {
    int type_counts[CHAR_TYPE_COUNT];  // Count by character type
    int total_count;
    char top_chars[20];                // Top 20 most common chars
    int top_char_counts[20];
    int top_char_count;
} CharParamStats;

// Statistics for position parameters
typedef struct {
    int position_counts[MAX_POSITION_CHARS];  // Count for each position char
    int total_count;
    double avg_numeric_position;  // Average when converted to number
} PositionParamStats;

// Per-operation statistics
typedef struct {
    char op;
    int occurrence_count;
    CharParamStats char_params[3];     // Stats for each param slot
    PositionParamStats pos_params[3];
} OperationStats;

typedef struct {
    char op;
    int param_count;
    ParameterType param_types[3];
    OperationClass class_type;
    int max_useful_reps;
    const char* description;
} RuleOperation;

typedef struct {
    char full_op[32];
    int length;
    RuleOperation* op_def;
} ParsedOperation;

typedef struct {
    OperationClass* pattern;
    int length;
    int count;
    double probability;
    OperationStats* op_stats;  // Detailed stats for each op in pattern
} OpPattern;

typedef struct {
    OpPattern* patterns;
    int pattern_count;
    int total_rules;
    OperationStats* global_op_stats;  // Global stats across all operations
    int global_op_stats_count;
    int global_op_stats_capacity;
} PatternModel;

typedef enum {
    MODE_MUTATION,
    MODE_PATTERN_BASED,
    MODE_PATTERN_GUIDED,
    MODE_TRAIN
} GenerationMode;



#endif // RULECAT_TYPES_H
