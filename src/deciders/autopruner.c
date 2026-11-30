#include "autopruner.h"
#include "tm.h"
#include "backward.h"

#include <stdio.h>

Autopruner *autopruner_new(TuringMachine *tm, HaltConfig *config)
{
  if(!tm || !config)
  {
    fprintf(stderr, "Error: Invalid parameters passed to autopruner_new!");
    exit(EXIT_FAILURE);
  }

  Autopruner *ap = malloc(sizeof(Autopruner));
  if(!ap)
  {
    fprintf(stderr, "Error: Failed to allocate memory!");
    exit(EXIT_FAILURE);
  }

  ap->root = config;
  ap->tm = tm;

  return ap;
} 

void prune(HaltConfig *config)
{
  for(int i = 0; i < config->num_children; i++)
  {
    prune(config->children[i]);
  }

  free(config);
}