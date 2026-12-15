/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The architectures an architecture refers to (docs/ARCH.md, Sub-architectures)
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

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QRectF>

#include <cyberiada/cyberiadamlpp.h>

#include "arch_layout.h"
#include "arch_reference.h"

static const char* const ELEMENT_BOUNDARY = "boundary";
static const char* const LEVEL_SEPARATOR = " · ";

static QString str(const std::string& s)
{
    return QString::fromStdString(s);
}

// empty for a file that is not there
static QString fileState(const QString& path)
{
    QFileInfo info(path);
    if (!info.isFile()) return QString();
    return QString("%1:%2").arg(info.lastModified().toMSecsSinceEpoch()).arg(info.size());
}

bool ArchReference::current() const
{
    for (auto i = files.constBegin(); i != files.constEnd(); i++) {
        if (fileState(i.key()) != i.value()) return false;
    }
    return true;
}

QString ArchReference::reason() const
{
    switch (state) {
    case None:
    case Read:
        break;
    case Unsaved:
        return QCoreApplication::translate("ArchReference", "the reference is relative to the file of this architecture, which is not saved yet");
    case Missing:
        return QCoreApplication::translate("ArchReference", "there is no such file");
    case Unreadable:
        return QCoreApplication::translate("ArchReference", "the file cannot be read as a diagram");
    case Foreign:
        return QCoreApplication::translate("ArchReference", "the file is not an architecture");
    case Cycle:
        return QCoreApplication::translate("ArchReference", "the references of the architectures make a cycle");
    }
    return QString();
}

QString ArchReference::stateName() const
{
    switch (state) {
    case None:       break;
    case Read:       return "read";
    case Unsaved:    return "unsaved";
    case Missing:    return "missing";
    case Unreadable: return "unreadable";
    case Foreign:    return "not an architecture";
    case Cycle:      return "cycle";
    }
    return "none";
}

QString ArchReference::levelText() const
{
    QStringList parts;
    if (!level.isEmpty()) parts << level;
    if (!time.isEmpty()) parts << time;
    return parts.join(QString::fromUtf8(LEVEL_SEPARATOR));
}

ArchReferences& ArchReferences::instance()
{
    static ArchReferences references;
    return references;
}

ArchReference ArchReferences::reference(const QString& base, const QString& file)
{
    ArchReference result;
    if (file.isEmpty()) return result;
    if (base.isEmpty() && QFileInfo(file).isRelative()) {
        result.state = ArchReference::Unsaved;
        return result;
    }
    QFileInfo info(QDir(QFileInfo(base).absolutePath()).absoluteFilePath(file));
    result.file = QDir::cleanPath(info.absoluteFilePath());
    QString path = info.canonicalFilePath();
    if (path.isEmpty() || !info.isFile()) {
        result.state = ArchReference::Missing;
        result.files.insert(result.file, QString());
        return result;
    }
    int state = ElementLibrary::instance().state();
    if (state != libraryState) {
        cache.clear();
        libraryState = state;
    }
    bool outer = chain.isEmpty();
    if (outer && !base.isEmpty()) chain.append(QFileInfo(base).canonicalFilePath());
    auto looped = [this](const ArchReference& r) {
        for (const QString& f : chain) {
            if (r.files.contains(f)) return true;
        }
        return false;
    };
    auto known = cache.constFind(path);
    if (chain.contains(path)) {
        result.state = ArchReference::Cycle;
        result.files.insert(path, fileState(path));
    } else if (known != cache.constEnd() && known.value().current()) {
        result = known.value();
        if (looped(result)) {
            result.state = ArchReference::Cycle;
            result.ports.clear();
        }
    } else {
        chain.append(path);
        result = read(path);
        chain.removeLast();
        // a cycle may be of the holding document alone: found again each time
        if (result.state != ArchReference::Cycle) cache.insert(path, result);
    }
    if (outer) chain.clear();
    return result;
}

ArchReference ArchReferences::read(const QString& path)
{
    ArchReference result;
    result.file = path;
    result.files.insert(path, fileState(path));
    Cyberiada::LocalDocument document;
    try {
        document.open(path.toStdString(), Cyberiada::formatDetect, Cyberiada::geometryFormatQt,
                      false, false, false, false, false, false, true);
    } catch (const Cyberiada::Exception&) {
        result.state = ArchReference::Unreadable;
        return result;
    }
    if (!document.is_architecture()) {
        result.state = ArchReference::Foreign;
        return result;
    }
    result.name = str(document.get_name());
    result.level = str(document.meta().get_string(CYBERIADA_ARCH_RECORD_LEVEL));
    result.time = str(document.meta().get_string(CYBERIADA_ARCH_RECORD_TIME));

    ArchLayout layout(&document);
    ArchNets nets(&document, layout);
    QRectF drawn;
    for (const ArchElementPlace& place : layout.elements()) {
        drawn |= QRectF(place.scene.x() - place.size.width() / 2, place.scene.y() - place.size.height() / 2,
                        place.size.width(), place.size.height());
        for (auto i = place.reference.files.constBegin(); i != place.reference.files.constEnd(); i++) {
            result.files.insert(i.key(), i.value());
        }
        if (place.reference.state == ArchReference::Cycle) {
            result.state = ArchReference::Cycle;
            return result;
        }
    }
    for (const ArchElementPlace& place : layout.elements()) {
        if (place.element->get_type() != Cyberiada::elementArchElement) continue;
        const Cyberiada::ArchElement* element = static_cast<const Cyberiada::ArchElement*>(place.element);
        if (element->get_element_type() != ELEMENT_BOUNDARY) continue;
        ElementPort port;
        port.name = str(element->get_id());
        port.title = str(element->get_title());
        // the only port of the boundary element
        int net = place.ports.isEmpty() ? -1 : nets.portNet(port.name, place.ports.first().name);
        port.kind = nets.kind(net, &port.voltage);
        port.side = place.scene.x() > drawn.center().x() ? "right" : "left";
        result.ports.append(port);
    }
    result.state = ArchReference::Read;
    return result;
}
