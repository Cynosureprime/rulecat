#include "types.h"
#include <stdio.h>
#include <stdlib.h>

void save_model(PatternModel* model, const char* filename) {
    FILE* f = fopen(filename, "wb");
    if (!f) return;

    // Save basic model info
    fwrite(&model->pattern_count, sizeof(int), 1, f);
    fwrite(&model->total_rules, sizeof(int), 1, f);
    fwrite(&model->global_op_stats_count, sizeof(int), 1, f);

    // Save global operation statistics
    for (int i = 0; i < model->global_op_stats_count; i++) {
        fwrite(&model->global_op_stats[i], sizeof(OperationStats), 1, f);
    }

    // Save patterns
    for (int i = 0; i < model->pattern_count; i++) {
        fwrite(&model->patterns[i].length, sizeof(int), 1, f);
        fwrite(&model->patterns[i].count, sizeof(int), 1, f);
        fwrite(&model->patterns[i].probability, sizeof(double), 1, f);
        fwrite(model->patterns[i].pattern, sizeof(OperationClass), model->patterns[i].length, f);

        // Save pattern-specific operation statistics
        int has_stats = (model->patterns[i].op_stats != NULL);
        fwrite(&has_stats, sizeof(int), 1, f);
        if (has_stats) {
            fwrite(model->patterns[i].op_stats, sizeof(OperationStats),
                   model->patterns[i].length, f);
        }
    }

    fclose(f);
}

PatternModel* load_model(const char* filename) {
    FILE* f = fopen(filename, "rb");
    if (!f) return NULL;

    PatternModel* model = malloc(sizeof(PatternModel));

    // Load basic model info

    if (fread(&model->pattern_count, sizeof(int), 1, f) != 1)
    {
        fprintf(stderr,"Error reading model\n");
        exit(1);
    }

    if (fread(&model->total_rules, sizeof(int), 1, f) != 1)
    {
        fprintf(stderr,"Error reading model\n");
        exit(1);
    }
    if (fread(&model->global_op_stats_count, sizeof(int), 1, f) != 1)
    {
        fprintf(stderr,"Error reading model\n");
        exit(1);
    }

    // Load global operation statistics
    model->global_op_stats_capacity = model->global_op_stats_count;
    model->global_op_stats = malloc(sizeof(OperationStats) * model->global_op_stats_count);
    for (int i = 0; i < model->global_op_stats_count; i++) {
        (void)fread(&model->global_op_stats[i], sizeof(OperationStats), 1, f);
    }

    // Load patterns
    model->patterns = malloc(sizeof(OpPattern) * model->pattern_count);
    for (int i = 0; i < model->pattern_count; i++) {
        fread(&model->patterns[i].length, sizeof(int), 1, f);
        fread(&model->patterns[i].count, sizeof(int), 1, f);
        fread(&model->patterns[i].probability, sizeof(double), 1, f);

        model->patterns[i].pattern = malloc(sizeof(OperationClass) * model->patterns[i].length);
        fread(model->patterns[i].pattern, sizeof(OperationClass), model->patterns[i].length, f);

        // Load pattern-specific operation statistics
        int has_stats;
        fread(&has_stats, sizeof(int), 1, f);
        if (has_stats) {
            model->patterns[i].op_stats = malloc(sizeof(OperationStats) * model->patterns[i].length);
            fread(model->patterns[i].op_stats, sizeof(OperationStats),
                  model->patterns[i].length, f);
        } else {
            model->patterns[i].op_stats = NULL;
        }
    }

    fclose(f);
    return model;
}

void free_model(PatternModel* model) {
    if (!model) return;

    // Free global stats
    if (model->global_op_stats) {
        free(model->global_op_stats);
    }

    // Free patterns
    for (int i = 0; i < model->pattern_count; i++) {
        free(model->patterns[i].pattern);
        if (model->patterns[i].op_stats) {
            free(model->patterns[i].op_stats);
        }
    }
    free(model->patterns);
    free(model);
}
