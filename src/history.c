// SPDX-License-Identifier: GPL-3.0-or-later
#include "history.h"

#include "write.h"

#include <stdlib.h>
#include <string.h>

static void free_step(Step *step)
{
    free(step->nodes);
    free(step->text);
    *step = (Step){0};
}

void history_clear(History *history)
{
    for (int i = 0; i < history->count; i++) {
        free_step(&history->steps[i]);
    }
    history->count = history->now = 0;
}

void history_add(History *history, const Graph *graph, const Graph *originals, int inside)
{
    Step step = {.count = graph->count, .original_count = originals->count, .inside = inside,
        .color_count = graph->color_count, .only_offered = graph->only_offered};
    memcpy(step.colors, graph->colors, sizeof(step.colors));
    step.text = graph_write(graph, originals);
    if (step.text == NULL) {
        return;
    }
    if (history->count > 0 && strcmp(step.text, history->steps[history->now].text) == 0) {
        history->steps[history->now].inside = inside;
        free_step(&step);
        return;
    }
    // Only the nodes that are there, because a whole graph is about 3 MB. One more, so that it is never empty.
    step.nodes = malloc((size_t)(step.count + step.original_count + 1) * sizeof(Node));
    if (step.nodes == NULL) {
        free_step(&step);
        return;
    }
    memcpy(step.nodes, graph->nodes, (size_t)step.count * sizeof(Node));
    memcpy(step.nodes + step.count, originals->nodes, (size_t)step.original_count * sizeof(Node));

    while (history->count > history->now + 1) {
        free_step(&history->steps[--history->count]);
    }
    int nodes = step.count + step.original_count;
    for (int i = 0; i < history->count; i++) {
        nodes += history->steps[i].count + history->steps[i].original_count;
    }
    while (history->count == HISTORY_MAX || (history->count > 0 && nodes > HISTORY_MAX_NODES)) {
        nodes -= history->steps[0].count + history->steps[0].original_count;
        free_step(&history->steps[0]);
        history->count--;
        memmove(&history->steps[0], &history->steps[1], (size_t)history->count * sizeof(Step));
    }
    history->now = history->count;
    history->steps[history->count++] = step;
}

bool history_can_go(const History *history, int direction)
{
    const int next = history->now + direction;
    return next >= 0 && next < history->count;
}

bool history_go(History *history, int direction, Graph *graph, Graph *originals, int *inside)
{
    if (!history_can_go(history, direction)) {
        return false;
    }
    history->now += direction;
    const Step *step = &history->steps[history->now];
    graph->count = step->count;
    originals->count = step->original_count;
    memcpy(graph->nodes, step->nodes, (size_t)step->count * sizeof(Node));
    memcpy(originals->nodes, step->nodes + step->count, (size_t)step->original_count * sizeof(Node));
    memcpy(graph->colors, step->colors, sizeof(graph->colors));
    graph->color_count = step->color_count;
    graph->only_offered = step->only_offered;
    *inside = step->inside;
    return true;
}
