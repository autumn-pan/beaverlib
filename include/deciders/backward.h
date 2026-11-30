#ifndef BR_H
#define BR_H

#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <ctype.h>

#include "tape.h"
#include "tm.h"

// TODO: split this into a segregated list for efficiency
typedef struct {
  // What state does the predecessor come from?
  uint8_t *state;

  // What direction does the predecessor need to be relative to the successor?
  bool *direction;

  // What symbol does the predecessor demand?
  // This is equivalent to the "write" parameter
  bool *req_symbol;

  // This is probably obsolete
  uint8_t *req_state;

  // What symbol does the predecessor write?
  // This is equivalent to the symbolic index on the transition table
  bool *new_symbol;

  // Number of predecessors; length of each array
  size_t num_pred;
} InverseEntry;

typedef struct halt_config
{
  struct halt_config **children;
  size_t num_children;
  uint8_t state;

  struct halt_config *parent;
  bool has_parent;

  // Supremum and infimum of the known intervals on the tape
  // Since the tape is discrete, the indices themselves are not included
  size_t known_sup;
  size_t known_inf;

  Tape *tape;
  size_t global_id;
} HaltConfig;

typedef struct
{
  HaltConfig *root;
  
  InverseEntry **inverse_table;
} DeciderBR;

DeciderBR *br_decider_gen(TuringMachine *tm);
void dump_br_table(DeciderBR *decider);
void br_step(DeciderBR *decider, HaltConfig *config);
bool br_step_recursive(DeciderBR *decider, HaltConfig *config);
void dump_config(HaltConfig *config);
void gen_graphviz(HaltConfig *root);

typedef struct {
  HaltConfig **l1;
  HaltConfig **l2;
  size_t l1_size;
  size_t l2_size;

  HaltConfig *root;
  InverseEntry **inverse_table;
} BFSBR;

void run_br_bfs(BFSBR *decider, size_t num_iterations);
BFSBR *gen_BFSBR(TuringMachine *tm);
HaltConfig *parse_config(char *src);


#endif