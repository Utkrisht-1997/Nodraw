// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_VARIATION_H
#define NODRAW_VARIATION_H

#include "graph.h"

#include <stdint.h>

// Whether a setting can be different in every variation. A text or a setting without a name can't.
bool variation_is_possible(NodeKind kind, int setting);

// A range that is useful to begin with: a quarter smaller to a quarter larger, all choices, or a brighter color.
Range variation_suggest(const Node *node, int setting);

// Gives every setting that has a range a value from it. The same seed always gives the same values, and nodes with the
// same name in different boxes get the same ones. What is animated stays as it is.
void variation_apply(Graph *graph, uint32_t seed);

bool variation_exists(const Graph *graph);

#endif
