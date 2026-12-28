/*
 * OpenKal - an open source KalOnline client and server.
 * Copyright (C) 2026 OpenKal contributors
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "OriginalFiles.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QImageReader>
#include <QJsonArray>
#include <QRegularExpression>
#include <QSet>

#include <algorithm>
#include <tuple>

namespace openkal::content_editor {
    namespace {
        constexpr int kMaximumIndex = 99;

        QString child(const QString& directory, const QString& name) {
            const auto matches = QDir(directory).entryList({name}, QDir::AllEntries);
            return matches.isEmpty() ? QString{} : QDir(directory).filePath(matches.front());
        }

        QString subdirectory(const QString& data, const QString& relative) {
            QString path = data;
            for (const auto& part : relative.split('/')) {
                const auto next = child(path, part);
                path = next.isEmpty() ? QDir(path).filePath(part) : next;
            }
            return path;
        }

        QByteArray contents(const QString& path) {
            QFile file(path);
            return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray{};
        }

        QRegularExpression ignoring_case(const QString& pattern) {
            return QRegularExpression(QRegularExpression::anchoredPattern(pattern),
                                      QRegularExpression::CaseInsensitiveOption);
        }

        QStringList texture_names(const QByteArray& model) {
            static const QRegularExpression name(R"(([\w \-.()#~!+]{1,60})\.(?:dds|tga|bmp|gtx))",
                                                 QRegularExpression::CaseInsensitiveOption);
            QStringList names;
            auto matches = name.globalMatch(QString::fromLatin1(model));
            while (matches.hasNext()) {
                names.append(matches.next().captured(1));
            }
            names.removeDuplicates();
            return names;
        }

        bool copy_file(const QString& source, const QString& target) {
            return QDir().mkpath(QFileInfo(target).absolutePath()) && QFile::copy(source, target);
        }
    }  // namespace

    QString find_client_data(const QString& folder) {
        QStringList candidates{folder, child(folder, "data")};
        for (const auto& entry : QDir(folder).entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
            candidates.append(child(QDir(folder).filePath(entry), "data"));
        }
        for (const auto& candidate : candidates) {
            if (!candidate.isEmpty() && !child(candidate, "HyperText").isEmpty()) {
                return candidate;
            }
        }
        return {};
    }

    QStringList item_icons(const QString& data) {
        const QDir directory(subdirectory(data, "HyperText"));
        QStringList paths;
        for (const auto& name : directory.entryList({"*.bmp"}, QDir::Files, QDir::Name)) {
            const auto path = directory.filePath(name);
            const auto size = QImageReader(path).size();
            if (size.width() == size.height() && size.width() >= 30 && size.width() <= 48) {
                paths.append(path);
            }
        }
        return paths;
    }

    std::optional<ModelFamily> model_family(const QJsonObject& item) {
        struct Letters {
            QChar weapon;
            QChar clothes;
        };
        static const QHash<QString, Letters> jobs{{"knight", {'S', 'W'}},
                                                  {"mage", {'G', 'R'}},
                                                  {"magician", {'G', 'R'}},
                                                  {"archer", {'B', 'M'}},
                                                  {"thief", {'D', 'T'}}};
        static const QHash<QString, QChar> parts{{"upperarmor", 'a'},
                                                 {"lowerarmor", 'p'},
                                                 {"gauntlet", 'g'},
                                                 {"boots", 's'},
                                                 {"helmet", 'h'}};
        const auto kind = item.value("class").toArray();
        const auto job = jobs.constFind(item.value("limit").toObject().value("class").toString());
        if (job == jobs.cend()) {
            return std::nullopt;
        }
        const auto slot = kind.at(1).toString();
        if (kind.at(0) == QJsonValue("weapon") || slot == "shield") {
            return ModelFamily{"Item/Weapon",
                               QString("(P%1_%2)(\\d+)_()(\\d\\d)")
                                   .arg(job->weapon)
                                   .arg(slot == "shield" ? "B" : "[SC]")};
        }
        if (kind.at(0) == QJsonValue("defense") && parts.contains(slot)) {
            return ModelFamily{
                "Model/Clothes",
                QString("(C%1_)(\\d+)_(%2)(\\d\\d)").arg(job->clothes).arg(parts.value(slot))};
        }
        return std::nullopt;
    }

    QVector<ModelFile> models(const QString& data, const ModelFamily& family) {
        const QDir directory(subdirectory(data, family.directory));
        const auto pattern = ignoring_case(family.pattern);
        QVector<ModelFile> found;
        for (const auto& name : directory.entryList({"*.gb"}, QDir::Files, QDir::Name)) {
            const auto match = pattern.match(QFileInfo(name).completeBaseName());
            if (match.hasMatch()) {
                found.append({directory.filePath(name),
                              match.captured(2).toInt(),
                              match.captured(4).toInt()});
            }
        }
        std::stable_sort(found.begin(), found.end(), [](const auto& a, const auto& b) {
            return std::tie(a.action, a.index) < std::tie(b.action, b.index);
        });
        return found;
    }

    ImportResult
    import_art(QJsonObject item, const QString& data, const QString& icon, const QString& model) {
        ImportResult result;
        const auto icons = subdirectory(data, "HyperText");
        const auto icon_bytes = contents(icon);
        if (icon_bytes.isEmpty()) {
            result.error = "The picture could not be read:\n" + icon;
            return result;
        }
        const auto stem = QFileInfo(icon).completeBaseName();
        auto image = stem;
        auto present = child(icons, image + ".bmp");
        for (int copy = 2; !present.isEmpty() && contents(present) != icon_bytes; ++copy) {
            image = stem + '_' + QString::number(copy);
            present = child(icons, image + ".bmp");
        }

        // Every copy is planned first so that a problem leaves the game's folders unchanged.
        QVector<std::pair<QString, QString>> copies;
        if (present.isEmpty()) {
            copies.append({icon, QDir(icons).filePath(image + ".bmp")});
        }
        if (!model.isEmpty()) {
            const auto family = model_family(item);
            const auto match =
                family ? ignoring_case(family->pattern).match(QFileInfo(model).completeBaseName())
                       : QRegularExpressionMatch{};
            const auto model_bytes = contents(model);
            if (!match.hasMatch() || model_bytes.isEmpty()) {
                result.error = "This 3D model cannot be used for this kind of item:\n" + model;
                return result;
            }
            const auto directory = subdirectory(data, family->directory);
            const int action = match.captured(2).toInt();
            int index = match.captured(4).toInt();
            QSet<int> used;
            QString existing;
            for (const auto& other : models(data, *family)) {
                if (other.action != action) {
                    continue;
                }
                used.insert(other.index);
                if (existing.isEmpty() && contents(other.path) == model_bytes) {
                    existing = other.path;
                }
            }
            if (!existing.isEmpty()) {
                index = ignoring_case(family->pattern)
                            .match(QFileInfo(existing).completeBaseName())
                            .captured(4)
                            .toInt();
            } else {
                for (int next = 1; used.contains(index) && next <= kMaximumIndex; ++next) {
                    index = next;
                }
                if (used.contains(index)) {
                    result.error = "There is no free number left for this kind of 3D model.";
                    return result;
                }
                const QFileInfo source(model);
                const auto old_stem = source.completeBaseName();
                const auto new_stem = match.captured(1) + match.captured(2) + '_' +
                                      match.captured(3) +
                                      QString("%1").arg(index, 2, 10, QChar('0'));
                for (const auto& name : source.dir().entryList(
                         {old_stem + ".gb", old_stem + ".gt", old_stem + "_*.gb"}, QDir::Files)) {
                    const auto target = new_stem + name.mid(old_stem.size());
                    if (child(directory, target).isEmpty()) {
                        copies.append(
                            {source.dir().filePath(name), QDir(directory).filePath(target)});
                    }
                }
            }
            const auto textures = child(QFileInfo(model).absolutePath(), "Tex");
            const auto target_textures = subdirectory(directory, "Tex");
            for (const auto& name : texture_names(model_bytes)) {
                const auto source = child(textures, name + ".gtx");
                const auto target = child(target_textures, name + ".gtx");
                if (source.isEmpty()) {
                    if (target.isEmpty()) {
                        result.notes.append("Missing texture: " + name + ".gtx");
                    }
                } else if (target.isEmpty()) {
                    copies.append(
                        {source, QDir(target_textures).filePath(QFileInfo(source).fileName())});
                } else if (contents(source) != contents(target)) {
                    result.notes.append("Kept this game's own version of the texture " + name +
                                        ".gtx, so the colours may differ.");
                }
            }
            item["action"] = QJsonArray{action, index};
        }
        for (const auto& [source, target] : copies) {
            if (!copy_file(source, target)) {
                result.error = "The file could not be copied to:\n" + target;
                return result;
            }
        }
        item["image"] = image;
        result.item = item;
        return result;
    }
}  // namespace openkal::content_editor
