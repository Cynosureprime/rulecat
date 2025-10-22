
#ifndef RULECAT_MODELIO_H
#define RULECAT_MODELIO_H

void save_model(PatternModel* model, const char* filename);
void free_model(PatternModel* model);
PatternModel* load_model(const char* filename);

#endif
