/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The lines of a Markdown source: the code blocks and the inline spans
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

#ifndef CYBERIADA_MARKDOWN_LINES
#define CYBERIADA_MARKDOWN_LINES

#include <QString>
#include <QStringList>
#include <QVector>
#include <climits>

// the fence a line opens or closes: its character and length, 0 when it is none
int  markdownFenceOf(const QString& line, QChar* mark);
// a fence as the highlighter reads it (EDIT-TEXT-11, EDIT-INDENT-10): up to 3 spaces, ``` or
// ~~~ and a tag of one word or none; its marker and its tag
bool markdownFence(const QString& line, QString* marker, QString* tag);
// line by line from the first one: the line is a fence or stands between two; open keeps the
// fence of the block between the calls, empty at the start. Any words may follow an opening
// fence (no backtick after backticks, that is a code span), nothing a closing one
bool markdownFenced(const QString& line, QString* open);
// the fence of marker and tag closes the block the marker open opened: the same character, as
// long at least, no tag
bool markdownFenceCloses(const QString& open, const QString& marker, const QString& tag);

// a fenced code block: the lines of its fences, the indent and the tag of the opening one
struct MarkdownFencedBlock {
    int     open = 0;
    // the line count when it is not closed up to the last line read
    int     close = 0;
    int     indent = 0;
    QString tag;
};
// the fenced blocks of the lines up to the line last
QVector<MarkdownFencedBlock> markdownFencedBlocks(const QStringList& lines, int last = INT_MAX);
// four spaces or a tab before some text
bool markdownIndented(const QString& line);
// a bullet or an ordered list item: its marker and a space
bool markdownListItem(const QString& line);
// the spaces after a list marker that still belong to it; more make its text an indented code
const int MARKDOWN_MARKER_SPACES_MAX = 4;
// a list item on its line (EDIT-INDENT-11): the whitespace before its marker, the marker - a
// bullet, or a number of 1 to 9 digits and its delimiter - the whitespace after it, a task box;
// nothing may follow (an empty item)
struct MarkdownItem {
    QString indent;
    // `-`, `*`, `+`, or the number and `.` or `)`
    QString marker;
    // the number of an ordered item, -1 for a bullet
    int     number = -1;
    QString spaces;
    bool    task = false;
    // where its text starts in the line: past the marker, its spaces and its box
    int     text = 0;
};
bool    markdownItem(const QString& line, MarkdownItem* item);
// the start of the item after it: the same bullet or the next number with the same delimiter,
// the spaces (one past MARKDOWN_MARKER_SPACES_MAX), an open box after a task
QString markdownNextItem(const MarkdownItem& item);
// a word that opens a block at the start of a line (EDIT-MD-19/26)
bool markdownOpensBlock(const QString& word);
// the lines inside a fenced or an indented code block, the fences too (EDIT-AUTO-4)
QVector<bool> markdownCodeLines(const QStringList& lines);
// for each position from 0 to `to` of a line, a code span, a formula, a tag or a link
// target is open before it (EDIT-AUTO-4, EDIT-MD-19)
QVector<bool> markdownInlineOpen(const QString& line, int to);
// [from, to) of the line is in a code span, a formula, a tag, a link target or a URL
bool markdownInlineCodeAt(const QString& line, int from, int to);

#endif
