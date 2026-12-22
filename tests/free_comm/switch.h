// The fake <switch.h> of the free_comm suite: pctl's session and the two
// readings core/parental.c makes, answered by the test.
#pragma once
#include "../fake_switch_base.h"

typedef struct {
    u8   rating_age;
    bool sns_post_restriction;
    bool free_communication_restriction;
} PctlRestrictionSettings;

#ifdef __cplusplus
extern "C" {
#endif
Result pctlInitialize(void);
void   pctlExit(void);
Result pctlGetCurrentSettings(PctlRestrictionSettings *settings);
Result pctlIsRestrictionTemporaryUnlocked(bool *flag);
#ifdef __cplusplus
}
#endif
