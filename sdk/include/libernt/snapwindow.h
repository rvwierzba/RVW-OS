/*
 * PROJECT:     RVW OS
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Private USER calls and event for windows that share the screen
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

#pragma once

/* NtUserCallTwoParam(window, HTLEFT, HTTOPRIGHT, ...), FALSE when the window cannot be placed */
#define ROS_SNAP_WINDOW     0xfffd005b
/* NtUserCallTwoParam(window, 0) gives the edge, HTNOWHERE when the window is free */
#define ROS_SNAP_QUERY      0xfffd005c

/* Sent after a window went to an edge, which is the child id. From the range left to the system vendor */
#define EVENT_RVW_SNAPPED   0x01f0
