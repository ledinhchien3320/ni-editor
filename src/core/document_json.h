#pragma once
#include <QJsonObject>
#include <QStringList>
#include <optional>
#include "document.h"

namespace ni {

QJsonObject toJson(const Document&);
std::optional<Document> fromJson(const QJsonObject&, QString* error);
bool saveDocument(Document&, const QString& path, QString* error);
std::optional<Document> loadDocument(const QString& path, QString* error);
QStringList missingImages(const Document&);
int relinkImage(Document&, const QString& oldPath, const QString& newPath);

// Stable content keys used for change detection in the UI.
QByteArray elementKey(const Element&);
QByteArray pageKey(const Document&, int page);

// Helpers shared with template serialization.
QString colorToString(const QColor&);
QColor colorFromString(const QString&);
QJsonObject textStyleToJson(const TextStyle&);
TextStyle textStyleFromJson(const QJsonObject&);
QString alignToString(Qt::Alignment);
Qt::Alignment alignFromString(const QString&);

}  // namespace ni
