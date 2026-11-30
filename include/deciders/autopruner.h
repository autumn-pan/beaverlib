#ifndef AUTOPRUNER
#define AUTOPRUNER

#include "deciders/backward.h"
#include "tm.h"

enum PositionType {
  L_EXT,
  R_EXT,
  N_EXT,
  BI_EXT
};

enum PositionDemand {
  REQ_L_EXT,
  REQ_R_EXT,
  REQ_N_EXT,
  REQ_ANY
};

typedef struct {
  HaltConfig *root;
  TuringMachine *tm;
} Autopruner;

void prune(HaltConfig *config);


#endif