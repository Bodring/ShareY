#pragma once

// Use logical units (macOS points or Win32 DIPs), before subtracting a
// scrollbar. The host supplies the width of its labelled navigation rail.
typedef struct {
    int sidebar, inset, compactTitle;
    int autoCompact, compact, stackCards, stackFilters, stackActions;
} SYWorkspaceLayout;

static inline SYWorkspaceLayout syWorkspaceLayout(int width, int labelled, int collapse, int expandNarrow) {
    SYWorkspaceLayout layout = {0};
    layout.autoCompact = width < labelled + 592;
    layout.compact = layout.autoCompact ? !expandNarrow : !!collapse;
    layout.sidebar = layout.compact ? 78 : labelled;
    int pane = width - layout.sidebar;
    layout.inset = pane >= 592 ? 32 : pane <= 496 ? 20 : 20 + (pane-496)/8;
    int content = pane > 2*layout.inset ? pane - 2*layout.inset : 0;
    layout.compactTitle = content < 500;
    layout.stackCards = content < 600;
    layout.stackFilters = content < 610;
    layout.stackActions = content < 680;
    return layout;
}

// Balance short final rows instead of squeezing icons below their target size.
static inline int syToolColumns(int width, int count) {
    if (count < 1) return 1;
    int capacity = width < 24 ? 1 : width / 24;
    int rows = (count + capacity - 1) / capacity;
    return (count + rows - 1) / rows;
}
