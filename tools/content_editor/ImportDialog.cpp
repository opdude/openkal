/*
 * OpenKal - an open source KalOnline client and server.
 * Copyright (C) 2026 OpenKal contributors
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "ImportDialog.h"

#include <QComboBox>
#include <QCompleter>
#include <QDialogButtonBox>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHash>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QOpenGLContext>
#include <QPixmap>
#include <QPushButton>
#include <QSignalBlocker>
#include <QVBoxLayout>

#include <algorithm>
#include <utility>

namespace openkal::content_editor {
    namespace {
        constexpr int kPathRole = Qt::UserRole;
        constexpr int kItemRole = Qt::UserRole + 1;
        constexpr int kSearchRole = Qt::UserRole + 2;

        QString item_name(const QJsonObject& item) {
            return item.value("name").toString();
        }
    }  // namespace

    ImportDialog::ImportDialog(const Catalog& catalog,
                               QString data,
                               QString original,
                               const QString& selected,
                               QWidget* parent)
        : QDialog(parent), m_catalog(catalog), m_data(std::move(data)),
          m_original(std::move(original)) {
        setWindowTitle("Add an item from the original game");
        auto* layout = new QVBoxLayout(this);
        auto* columns = new QHBoxLayout;
        layout->addLayout(columns, 1);

        auto* left = new QVBoxLayout;
        columns->addLayout(left, 3);
        left->addWidget(new QLabel("<b>1. Click the item's picture</b>", this));
        auto* filters = new QHBoxLayout;
        m_search = new QLineEdit(this);
        m_search->setPlaceholderText("Search by item name");
        m_search->setClearButtonEnabled(true);
        filters->addWidget(m_search, 1);
        m_shown = new QComboBox(this);
        m_shown->addItems({"All pictures", "Only new to this game", "Only already in this game"});
        filters->addWidget(m_shown);
        left->addLayout(filters);
        m_icons = new QListWidget(this);
        m_icons->setObjectName("OriginalIcons");
        m_icons->setViewMode(QListView::IconMode);
        m_icons->setResizeMode(QListView::Adjust);
        m_icons->setMovement(QListView::Static);
        m_icons->setIconSize({40, 40});
        m_icons->setGridSize({112, 84});
        m_icons->setWordWrap(true);
        left->addWidget(m_icons, 1);

        auto* right = new QVBoxLayout;
        columns->addLayout(right, 2);
        right->addWidget(new QLabel("<b>2. Check the details</b>", this));
        auto* form = new QFormLayout;
        m_name = new QLineEdit(this);
        m_name->setObjectName("ImportName");
        form->addRow("Name", m_name);
        m_template = new QComboBox(this);
        m_template->setObjectName("ImportTemplate");
        m_template->setEditable(true);
        m_template->setInsertPolicy(QComboBox::NoInsert);
        m_template->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        m_template->completer()->setFilterMode(Qt::MatchContains);
        m_template->completer()->setCompletionMode(QCompleter::PopupCompletion);
        for (const auto& record : catalog.records()) {
            if (record.kind == Kind::Item && !item_name(record.object).isEmpty()) {
                m_template->addItem(title(record), identity(Kind::Item, record.object));
            }
        }
        m_template->setCurrentIndex(std::max(0, m_template->findData(selected)));
        form->addRow("Copy stats from", m_template);
        right->addLayout(form);
        right->addWidget(new QLabel("<b>3. Choose how it looks when worn</b>", this));
        m_models = new QListWidget(this);
        m_models->setObjectName("OriginalModels");
        right->addWidget(m_models, 1);
        QSurfaceFormat format;
        format.setVersion(3, 3);
        format.setProfile(QSurfaceFormat::CoreProfile);
        format.setDepthBufferSize(24);
        format.setStencilBufferSize(8);
        QOpenGLContext probe;
        probe.setFormat(format);
        if (probe.create() && !probe.isOpenGLES()) {
            m_view = std::make_unique<world_editor::WorldViewport>(m_world, this);
            m_view->setFormat(format);
            m_view->setMinimumSize(260, 230);
            right->addWidget(m_view.get(), 2);
        }
        m_hint = new QLabel(this);
        m_hint->setWordWrap(true);
        right->addWidget(m_hint);

        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
        m_add = buttons->addButton("Add to my game", QDialogButtonBox::AcceptRole);
        m_add->setEnabled(false);
        layout->addWidget(buttons);
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
        connect(m_add, &QPushButton::clicked, this, &ImportDialog::import);
        connect(m_search, &QLineEdit::textChanged, this, &ImportDialog::filter_icons);
        connect(m_shown, &QComboBox::currentIndexChanged, this, &ImportDialog::filter_icons);
        connect(m_icons, &QListWidget::currentItemChanged, this, &ImportDialog::choose_icon);
        connect(m_template, &QComboBox::currentIndexChanged, this, &ImportDialog::choose_template);
        connect(m_models, &QListWidget::currentItemChanged, this, &ImportDialog::choose_model);
        fill_icons();
        choose_template();
        resize(1100, 680);
    }

    const QJsonObject& ImportDialog::item() const {
        return m_item;
    }

    const QStringList& ImportDialog::notes() const {
        return m_notes;
    }

    QJsonObject ImportDialog::starting_item() const {
        const auto* record = m_catalog.find(Kind::Item, m_template->currentData().toString());
        return record ? record->object : QJsonObject{};
    }

    QString ImportDialog::model_of(const QJsonObject& item) const {
        const auto family = model_family(item);
        const auto action = item.value("action").toArray();
        if (family) {
            for (const auto& model : models(m_data, *family)) {
                if (model.action == action.at(0).toInt() && model.index == action.at(1).toInt()) {
                    return model.path;
                }
            }
        }
        return {};
    }

    void ImportDialog::fill_icons() {
        QHash<QString, QStringList> ids;
        QHash<QString, QStringList> names;
        for (const auto& record : m_catalog.records()) {
            const auto name = item_name(record.object);
            const auto image = record.object.value("image").toString().toLower();
            if (record.kind == Kind::Item && !name.isEmpty() && !image.isEmpty()) {
                ids[image].append(identity(Kind::Item, record.object));
                names[image].append(name);
            }
        }
        auto paths = item_icons(m_original);
        std::stable_partition(paths.begin(), paths.end(), [&](const QString& path) {
            return ids.contains(QFileInfo(path).completeBaseName().toLower());
        });
        for (const auto& path : paths) {
            const auto stem = QFileInfo(path).completeBaseName();
            const auto known = names.value(stem.toLower());
            const QPixmap picture(path);
            auto* entry =
                new QListWidgetItem(QIcon(picture), known.isEmpty() ? stem : known.front());
            entry->setData(kPathRole, path);
            entry->setData(kItemRole, ids.value(stem.toLower()).value(0));
            entry->setData(kSearchRole, stem + '\n' + known.join('\n'));
            entry->setToolTip(known.isEmpty() ? stem + "\nNot used by an item in this game"
                                              : known.mid(0, 12).join('\n'));
            entry->setSizeHint({108, 80});
            m_icons->addItem(entry);
        }
    }

    void ImportDialog::filter_icons() {
        for (int row = 0; row < m_icons->count(); ++row) {
            auto* entry = m_icons->item(row);
            const bool known = !entry->data(kItemRole).toString().isEmpty();
            entry->setHidden((m_shown->currentIndex() == 1 && known) ||
                             (m_shown->currentIndex() == 2 && !known) ||
                             !entry->data(kSearchRole)
                                  .toString()
                                  .contains(m_search->text().trimmed(), Qt::CaseInsensitive));
        }
    }

    void ImportDialog::choose_icon() {
        const auto* entry = m_icons->currentItem();
        m_add->setEnabled(entry != nullptr);
        if (!entry) {
            return;
        }
        m_name->setText(entry->text());
        const int known = m_template->findData(entry->data(kItemRole));
        if (known >= 0) {
            m_template->setCurrentIndex(known);
        }
        m_hint->setText(known >= 0 ? "This game already has this item, so its stats and look are "
                                     "filled in. You get your own copy to change."
                                   : "This picture is new to this game. Pick a similar item under "
                                     "\"Copy stats from\", then pick the look below.");
    }

    void ImportDialog::choose_template() {
        const QSignalBlocker blocked(m_models);
        m_models->clear();
        const auto item = starting_item();
        auto* same = new QListWidgetItem("Same as " + item_name(item), m_models);
        same->setData(kPathRole, QString{});
        if (const auto family = model_family(item)) {
            QStringList present;
            for (const auto& model : models(m_data, *family)) {
                present.append(QFileInfo(model.path).completeBaseName().toLower());
            }
            for (const bool wanted : {true, false}) {
                for (const auto& model : models(m_original, *family)) {
                    const auto stem = QFileInfo(model.path).completeBaseName();
                    const bool is_new = !present.contains(stem.toLower());
                    if (is_new == wanted) {
                        auto* entry =
                            new QListWidgetItem(is_new ? stem + "  (new)" : stem, m_models);
                        entry->setData(kPathRole, model.path);
                    }
                }
            }
        }
        m_models->setCurrentRow(0);
        choose_model();
    }

    void ImportDialog::choose_model() {
        const auto* entry = m_models->currentItem();
        if (!m_view || !entry) {
            return;
        }
        auto path = entry->data(kPathRole).toString();
        if (path.isEmpty()) {
            path = model_of(starting_item());
        }
        world_editor::WorldViewport::Preview scene;
        if (!path.isEmpty()) {
            scene.parts.push_back(path.toStdString());
        }
        m_view->set_preview(std::move(scene), true);
    }

    void ImportDialog::import() {
        const auto* icon = m_icons->currentItem();
        const auto* model = m_models->currentItem();
        const auto name = m_name->text().simplified();
        if (!icon || !model || name.isEmpty()) {
            QMessageBox::information(this, windowTitle(), "Pick a picture and type a name first.");
            return;
        }
        auto item = starting_item();
        item["name"] = name;
        auto result = import_art(
            item, m_data, icon->data(kPathRole).toString(), model->data(kPathRole).toString());
        if (!result.error.isEmpty()) {
            QMessageBox::critical(this, windowTitle(), result.error);
            return;
        }
        m_item = result.item;
        m_notes = result.notes;
        accept();
    }
}  // namespace openkal::content_editor
