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
#ifndef TIMING_LOG_H
#define TIMING_LOG_H

#include <QElapsedTimer>
#include <QLoggingCategory>

// silent unless QT_LOGGING_RULES="cyberiada.timing.debug=true" (docs/TESTING.md, Measuring the speed)
Q_DECLARE_LOGGING_CATEGORY(timingLog)

// a step whose milliseconds are logged at the end of its scope; a step inside it comes first
class TimedStep {
public:
    // the name is a literal
    explicit TimedStep(const char* name);
    ~TimedStep();

private:
    Q_DISABLE_COPY(TimedStep)

    const char* name;
    QElapsedTimer clock;
};

#endif
