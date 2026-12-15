/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The time of the costly steps in the log
 *
 * Copyright (C) 2026 Alexey Fedoseev <aleksey@fedoseev.net>
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 3 of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see https://www.gnu.org/licenses/
 *
 * ----------------------------------------------------------------------------- */
#include "timing_log.h"

Q_LOGGING_CATEGORY(timingLog, "cyberiada.timing", QtInfoMsg)

static const double NSECS_PER_MSEC = 1e6;

TimedStep::TimedStep(const char* stepName):
    name(stepName)
{
    if (timingLog().isDebugEnabled()) clock.start();
}

TimedStep::~TimedStep()
{
    if (clock.isValid()) qCDebug(timingLog, "%s: %.1f ms", name, clock.nsecsElapsed() / NSECS_PER_MSEC);
}
