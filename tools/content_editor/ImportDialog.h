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

#include "Catalog.h"
#include "OriginalFiles.h"
#include "WorldViewport.h"

#include <QDialog>

#include <memory>

class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;

namespace openkal::content_editor {
    /** Picture browser that turns art from another client into a new item. */
    class ImportDialog final : public QDialog {
      public:
        /** @param catalog Items used for names and as starting points.
         * @param data This game's client data directory.
         * @param original Client data directory to browse.
         * @param selected Identifier of the item preselected as the starting point.
         * @param parent Owning widget.
         */
        ImportDialog(const Catalog& catalog,
                     QString data,
                     QString original,
                     const QString& selected,
                     QWidget* parent = nullptr);

        /** @return Completed definition without a new identifier. */
        [[nodiscard]] const QJsonObject& item() const;

        /** @return Messages about files that were missing or kept. */
        [[nodiscard]] const QStringList& notes() const;

      private:
        void fill_icons();
        void filter_icons();
        void choose_icon();
        void choose_template();
        void choose_model();
        void import();
        [[nodiscard]] QJsonObject starting_item() const;
        [[nodiscard]] QString model_of(const QJsonObject& item) const;

        const Catalog& m_catalog;
        QString m_data;
        QString m_original;
        QJsonObject m_item;
        QStringList m_notes;
        QLineEdit* m_search;
        QComboBox* m_shown;
        QListWidget* m_icons;
        QLineEdit* m_name;
        QComboBox* m_template;
        QListWidget* m_models;
        QLabel* m_hint;
        QPushButton* m_add;
        world_editor::WorldDocument m_world;
        std::unique_ptr<world_editor::WorldViewport> m_view;
    };
}  // namespace openkal::content_editor
