#include "deciders/backward.h"
#include "tm.h"
#include "tape.h"
#include "parser.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

size_t counter = 0;
// Not optimal but proportionally irrelevant
InverseEntry *inverse_entry_gen(TuringMachine *tm, uint8_t state)
{
  InverseEntry *entry = malloc(sizeof(InverseEntry));
  if(!entry)
    return NULL;

  // Transition table for the tm
  Instruction **table = tm->trans_table;

  // List of every instruction that is a predecessor to the state
  Instruction *candidate_list = NULL;
  entry->num_pred = 0;

  // Generate candidate_list
  for(int i = 0; i < 2; i++)
  {
    for(int j = 0; j < 6; j++)
    {
      Instruction candidate = table[i][j];
      if(candidate.next_state == state)
      {
        entry->num_pred++;
        candidate_list = realloc(candidate_list, entry->num_pred*sizeof(Instruction));
        if(!candidate_list)
        {
          printf("Error");
          fflush(stdout);
          return NULL;
        }

        candidate_list[entry->num_pred - 1] = candidate;
      }
    }
  }

  // Process the candidate list
  entry->direction = calloc(entry->num_pred, sizeof(bool));
  entry->new_symbol = calloc(entry->num_pred, sizeof(bool));
  entry->req_symbol = calloc(entry->num_pred, sizeof(bool));
  entry->state = calloc(entry->num_pred, sizeof(uint8_t));

  // Check if there was an allocation error
  if(!entry->direction || !entry->new_symbol || !entry->req_symbol || !entry->state)
    return NULL;


  for(int i = 0; i < entry->num_pred; i++)
  {
    entry->direction[i] = !candidate_list[i].move;
    entry->new_symbol[i] = candidate_list[i].req_symbol;
    entry->req_symbol[i] = candidate_list[i].write;
    entry->state[i] = candidate_list[i].req_state;
  }

  return entry;
}

HaltConfig *halt_config_new(uint8_t state, Tape *tape)
{
  HaltConfig *config = malloc(sizeof(HaltConfig));
  if(!config)
  {
    printf("Fatal Error: Failed to allocate memory!");
    fflush(stdout);
    return NULL;
  }

  counter++;
  config->global_id = counter - 1;

  config->num_children = 0;
  config->state = state;
  config->tape = tape;
  config->children = NULL;

  return config;
}

void append_config(HaltConfig *parent, HaltConfig *child)
{
  if(!parent || !child)
  {
    fprintf(stderr, "Error: Illegal parameters passed to append_config!");
    exit(EXIT_FAILURE);
  }

  parent->num_children++;
  parent->children = realloc(parent->children, parent->num_children);

  if(!parent->children)
  {
    printf("Fatal Error: Failed to allocate memory!");
    fflush(stdout);
  }

  parent->children[parent->num_children - 1] = child;

  child->parent = parent;
}

DeciderBR *br_decider_gen(TuringMachine *tm)
{
  printf("BR Debug Content: \n");
  DeciderBR *decider = malloc(sizeof(DeciderBR));
  if(!decider)
    return NULL;

  Instruction **table = tm->trans_table;
  decider->inverse_table = calloc(6, sizeof(InverseEntry));
  for(int i = 0; i < 6; i++)
  {
    decider->inverse_table[i] = inverse_entry_gen(tm, i);
  }
  
  // Find the halt state
  uint8_t halt_i = UINT8_MAX;
  uint8_t halt_j = UINT8_MAX;

  for(int i = 0; i < 2; i++)
  {
    for(int j = 0; j < 6; j++)
    {      
      if(table[i][j].next_state == (uint8_t)('-' - 'A'))
      {
        printf("Halt state found!\n");
        halt_i = i;
        halt_j = j;
      }
    }
  }

  Tape *initial_tape = tape_new();
  write2(initial_tape, halt_i);
  decider->root = halt_config_new(halt_j, initial_tape);
  decider->root->known_inf = 0;
  decider->root->known_sup = 1;
  printf("Halt i-index: %i\n", halt_i);
  printf("Halt j-index: %i\n", halt_j);
  if(halt_i == UINT8_MAX)
  {
    fprintf(stderr, "Fatal Error: Halting state not detected!");
    exit(EXIT_FAILURE);
  }

  return decider;
}

void dump_br_table(DeciderBR *decider)
{
  printf("Dumping BR Table: \n\n");
  for(int i = 0; i < 6; i++)
  {
    InverseEntry *entry = decider->inverse_table[i];

    printf("%c: ", i+'A');
    for(int j = 0; j < entry->num_pred; j++)
    {
      printf("%i ", entry->req_symbol[j]);
      printf("%i%i%c  ", entry->direction[j], entry->new_symbol[j], entry->state[j] + 'A');
    }

    printf("\n");
  }
}

void br_step(DeciderBR *decider, HaltConfig *config)
{
  // Fetch the relevant inverse table entry
  InverseEntry *entry = decider->inverse_table[config->state];

  for(int i = 0; i < entry->num_pred; i++)
  {
    int8_t dir = (!entry->direction[i] << 1) - 1;
    uint8_t req_state = entry->state[i];
    bool req_symbol = entry->req_symbol;

    bool new_dir = config->tape->head_dir;
    bool new_pos = config->tape->head_pos;

    if((int64_t)config->tape->head_pos + dir < 0)
    {
      new_dir = !config->tape->head_dir;
      new_pos = 0;
    }
    else
    {
      new_pos = new_pos + dir;
    }

    printf("New dir: %i, New pos: %i\n", new_dir, new_pos);
    printf("Read: %i\n", read_to_pos(config->tape, new_dir, new_pos));
    printf("Write value: %i\n", entry->req_symbol[i]);
    if(entry->req_symbol[i] != read_to_pos(config->tape, new_dir, new_pos))
      if((new_dir && new_pos < config->known_sup) || (!new_dir && new_pos < config->known_inf))
        continue;

    HaltConfig *child;

    Tape *new_tape = clone_tape(config->tape);
    new_tape->head_dir = new_dir;
    new_tape->head_pos = new_pos;
    write2(new_tape, entry->req_symbol[i]);
    child = halt_config_new(entry->state[i], new_tape);

    if(new_dir && new_pos > config->known_sup)
      child->known_sup++;
    else if(!new_dir && new_pos > config->known_inf)
      child->known_inf++;
    
    append_config(config, child);
  }
}

bool br_step_recursive(DeciderBR *decider, HaltConfig *config)
{
  counter++;
  if(!config)
  {
    printf("Fatal Error: Config not defined!");
    fflush(stdout);
    return false;
  }


  // Fetch the relevant inverse table entry
  InverseEntry *entry = decider->inverse_table[config->state];

  for(int i = 0; i < entry->num_pred; i++)
  {
    int8_t dir = (entry->direction[i] * 2) - 1;

    bool new_dir = config->tape->head_dir;
    int64_t new_pos = config->tape->head_pos;

    if(((int64_t)config->tape->head_pos + dir) < 0)
    {
      new_dir = !config->tape->head_dir;
      new_pos = 0;

    }
    else
      new_pos = new_pos + dir;

    /*
    printf("Dir: %i", dir);
    printf("Cycle index: %i\n", i);
    printf("Old dir: %i, Old pos: %i\n", config->tape->head_dir, config->tape->head_pos);

    printf("New dir: %i, New pos: %i\n", new_dir, new_pos);
    printf("Read: %i\n", read_to_pos(config->tape, new_dir, new_pos));
    printf("Write value: %i\n", entry->req_symbol[i]);
    */

    if(entry->req_symbol[i] != read_to_pos(config->tape, new_dir, new_pos))
      if((new_dir && new_pos < config->known_sup) || (!new_dir && new_pos < config->known_inf))
        continue;

    HaltConfig *child;

    Tape *new_tape = clone_tape(config->tape);
    new_tape->head_dir = new_dir;
    new_tape->head_pos = new_pos;
    /*
    printf("New cloned dir: %i\n", new_tape->head_dir);
    printf("New cloned pos: %i\n\n\n", new_tape->head_pos);
    */

    write2(new_tape, entry->new_symbol[i]);
    child = halt_config_new(entry->state[i], new_tape);

    if(!child)
    {
      printf("Error: Failed to form child!");
      fflush(stdout);
      return false;
    }

    child->known_inf = config->known_inf;
    child->known_sup = config->known_sup;

    if(new_dir && new_pos >= config->known_sup)
      child->known_sup++;
    else if(!new_dir && new_pos >= config->known_inf)
      child->known_inf++;
    
    append_config(config, child);
  }

  if(!config)
  {
    printf("Fatal Error: Config not defined!");
    fflush(stdout);
    return false;
  }

  if(counter >= 40)
  {
    printf("Exiting early to avoid stack overflow!\n");
    return false;
  }

  dump_config(config);

  if(config->num_children == 0)
    return true;

  for(int i = 0; i < config->num_children; i++)
  {
    if(!br_step_recursive(decider, config->children[i]))
      return false;
  }

  return true;
}

void dump_config(HaltConfig *config)
{
  Tape *tmp = clone_tape(config->tape);
  tmp->head_pos = config->known_inf;
  tmp->head_dir = 0;
  
  move2(tmp, 1);

  printf("\npos: %i, dir: %i, ", config->tape->head_pos, config->tape->head_dir);
  printf("inf: %i, sup: %i ", config->known_inf, config->known_sup);
  printf("tmp_p: %i, tmp_d: %i | ", tmp->head_pos, tmp->head_dir);

  while(tmp->head_dir != 1 || tmp->head_pos < config->known_sup)
  {
    if(tmp->head_dir == config->tape->head_dir && tmp->head_pos == config->tape->head_pos)
      printf("[%c:%i]", config->state+'A', read2(tmp));
    else
      printf("%i", read2(tmp));

    move2(tmp, 1);
  }
}

void dump_config_to_file(HaltConfig *config, FILE *file)
{
  Tape *tmp = clone_tape(config->tape);
  tmp->head_pos = config->known_inf;
  tmp->head_dir = 0;
  
  move2(tmp, 1);
  while(tmp->head_dir != 1 || tmp->head_pos < config->known_sup)
  {
    if(tmp->head_dir == config->tape->head_dir && tmp->head_pos == config->tape->head_pos)
      fprintf(file, "[%c:%i]", config->state+'A', read2(tmp));
    else
      fprintf(file, "%i", read2(tmp));

    move2(tmp, 1);
  }

  free(tmp);
}

void dump_graph(HaltConfig *config, FILE *file)
{
  for(int i = 0; i < config->num_children; i++)
  {
    fprintf(file, "\"");


    fprintf(file, "%i | ", config->global_id);


    dump_config_to_file(config, file);
    fprintf(file, "\" -> \"");
    fprintf(file, "%i | ", config->children[i]->global_id);

    dump_config_to_file(config->children[i], file);
    fprintf(file, "\"");
    fprintf(file, "\n");

    dump_graph(config->children[i], file);
  }
}

void gen_graphviz(HaltConfig *root) {
  FILE *file = fopen("out.txt", "w");

  if(!file)
    return;

  fprintf(file, "digraph B {\n");
  dump_graph(root, file);
  fprintf(file, "}");
}

BFSBR *gen_BFSBR(TuringMachine *tm)
{
  BFSBR *decider = malloc(sizeof(BFSBR));

  if(!decider)
    return NULL;

  DeciderBR *br = br_decider_gen(tm);
  decider->inverse_table = br->inverse_table;
  decider->root = br->root;

  decider->l1_size = 0;
  decider->l2_size = 0;

  decider->l1 = NULL;
  decider->l2 = NULL;
  return decider;
}

void append_BFSBR_l1(BFSBR *decider, HaltConfig *child)
{
  decider->l1_size++;
  decider->l1 = realloc(decider->l1, sizeof(HaltConfig *)*decider->l1_size);
  if(!decider->l1)
  {
    fprintf(stderr, "Error: Failed to allocate memory!");
    exit(EXIT_FAILURE);
  }

  decider->l1[decider->l1_size-1] = child;
}

void append_BFSBR_l2(BFSBR *decider, HaltConfig *child)
{
  decider->l2_size++;
  decider->l2 = realloc(decider->l2, sizeof(HaltConfig *)*decider->l2_size);
  if(!decider->l2)
  {
    fprintf(stderr, "Error: Failed to allocate memory!");
    exit(EXIT_FAILURE);
  }

  decider->l2[decider->l2_size-1] = child;
}

void br_bfs_step(BFSBR *decider, HaltConfig *config)
{
  if(!config)
  {
    printf("Fatal Error: Config not defined!");
    fflush(stdout);
    return;
  }

  // Fetch the relevant inverse table entry
  InverseEntry *entry = decider->inverse_table[config->state];

  for(int i = 0; i < entry->num_pred; i++)
  {
    int8_t dir = (entry->direction[i] * 2) - 1;

    bool new_dir = config->tape->head_dir;
    int64_t new_pos = config->tape->head_pos;

    if(((int64_t)config->tape->head_pos + dir) < 0)
    {
      new_dir = !config->tape->head_dir;
      new_pos = 0;
    }
    else
      new_pos = new_pos + dir;

    if(entry->req_symbol[i] != read_to_pos(config->tape, new_dir, new_pos))
      if((new_dir && new_pos < config->known_sup) || (!new_dir && new_pos < config->known_inf))
        continue;

    HaltConfig *child;

    Tape *new_tape = clone_tape(config->tape);
    new_tape->head_dir = new_dir;
    new_tape->head_pos = new_pos;
    /*
    printf("New cloned dir: %i\n", new_tape->head_dir);
    printf("New cloned pos: %i\n\n\n", new_tape->head_pos);
    */

    write2(new_tape, entry->new_symbol[i]);
    child = halt_config_new(entry->state[i], new_tape);

    if(!child)
    {
      printf("Error: Failed to form child!");
      fflush(stdout);
      return;
    }

    child->known_inf = config->known_inf;
    child->known_sup = config->known_sup;

    if(new_dir && new_pos >= config->known_sup)
      child->known_sup++;
    else if(!new_dir && new_pos >= config->known_inf)
      child->known_inf++;
    append_config(config, child);
    append_BFSBR_l2(decider, child);
  }
}

void run_br_bfs(BFSBR *decider, size_t num_iterations)
{
  append_BFSBR_l1(decider, decider->root);

  for(int i = 0; i < num_iterations; i++)
  {
    for(int j = 0; j < decider->l1_size; j++)
    {
      if(!decider || !decider->l1[j])
      {
        fprintf(stderr, "Error: Tried to access nonexistence l1!");
        exit(EXIT_FAILURE);
      }

      br_bfs_step(decider, decider->l1[j]);
    }

    free(decider->l1);
    decider->l1 = decider->l2;
    decider->l1_size = decider->l2_size;
    decider->l2 = NULL;
    decider->l2_size = 0;
  }
}

void catchar(char *str, char c)
{
  size_t len = strlen(str);
  str[len] = c;
  str[len+1] = '\0';
}

HaltConfig *parse_config(char *src)
{
  // Assumes that the src is perfectly valid
  char *ptr = src;
  size_t idx = 0;
  char tape[50] = "";
  while(!isalpha(*ptr))
  {
    catchar(tape, *ptr);

    ptr++;
    idx++;
  }

  char state = *ptr;
  size_t head_idx = idx;
  ptr++;
  idx++;

  while(idx < strlen(src))
  {
    catchar(tape, *ptr);
    idx++;
    ptr++;
  }

  Tape *normal_tape = tape_new();
  for(int i = 0; i < strlen(tape); i++)
  {
    write_to_pos(normal_tape, (bool)(tape[i] - '0'), 1, i);
  }

  normal_tape->head_pos = head_idx;

  HaltConfig *config = halt_config_new(state - 'A', normal_tape);
  config->known_inf = 0;
  config->known_sup = strlen(tape);

  return config;
}