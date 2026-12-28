/*
 * OpenKal - an open source KalOnline client and server.
 * Copyright (C) 2026 OpenKal contributors
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QVector>

#include <optional>

namespace openkal::content_editor {
    /** Model file names an item class may use, relative to a client data directory. */
    struct ModelFamily {
        QString directory;
        QString pattern;
    };

    /** A model file and the action numbers encoded in its name. */
    struct ModelFile {
        QString path;
        int action = 0;
        int index = 0;
    };

    /** Result of copying one item's art into the game's data directory. */
    struct ImportResult {
        QJsonObject item;
        QStringList notes;
        QString error;
    };

    /** Finds the client data directory in a folder picked by the user.
     * @param folder Game folder, its data folder, or a folder that directly contains the game.
     * @return Directory containing HyperText, or an empty string.
     */
    [[nodiscard]] QString find_client_data(const QString& folder);

    /** @param data Client data directory.
     * @return Paths of the square bitmaps that have the size of an item icon, sorted by name.
     */
    [[nodiscard]] QStringList item_icons(const QString& data);

    /** @param item Item definition with class and limit fields.
     * @return Matching model names, or no value for items that are not shown on a character.
     */
    [[nodiscard]] std::optional<ModelFamily> model_family(const QJsonObject& item);

    /** @param data Client data directory.
     * @param family Model names to list.
     * @return Models sorted by action and index.
     */
    [[nodiscard]] QVector<ModelFile> models(const QString& data, const ModelFamily& family);

    /** Copies an icon and optional model without replacing different files.
     * @param item Definition that receives the image and action fields.
     * @param data Destination client data directory.
     * @param icon Source icon path.
     * @param model Source model path, or empty to keep the item's current model.
     * @return Updated definition with notes about skipped files, or an error.
     */
    [[nodiscard]] ImportResult import_art(QJsonObject item,
                                          const QString& data,
                                          const QString& icon,
                                          const QString& model = {});
}  // namespace openkal::content_editor
