#include <QtTest>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QSvgRenderer>

static QJsonArray readIndex(const QString& path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return {};
    return QJsonDocument::fromJson(f.readAll()).array();
}

class TestAssetsDecor : public QObject {
    Q_OBJECT
private slots:
    void test_decorationsValid() {
        const QString dir = QString(NI_ASSETS_DIR) + "/decorations/";
        const auto idx = readIndex(dir + "index.json");
        QVERIFY(idx.size() >= 20);  // minimal set: lines, frames, marks
        QHash<QString, int> groups;
        const int cols = 8, cell = 160;
        QImage sheet(cols * cell, ((idx.size() + cols - 1) / cols) * cell, QImage::Format_ARGB32);
        sheet.fill(Qt::white);
        QPainter sp(&sheet);
        int i = 0;
        for (const auto& v : idx) {
            const auto o = v.toObject();
            groups[o["group"].toString()]++;
            QSvgRenderer r(dir + o["id"].toString() + ".svg");
            QVERIFY2(r.isValid(), qPrintable(o["id"].toString()));
            QImage img(600, 600, QImage::Format_ARGB32_Premultiplied);  // hairline ornaments need a real print-like size
            img.fill(Qt::transparent);
            {
                QPainter p(&img);
                r.render(&p, QRectF(0, 0, 600, 600));
                p.setCompositionMode(QPainter::CompositionMode_SourceIn);
                p.fillRect(img.rect(), Qt::red);
            }
            int red = 0;
            for (int y = 0; y < 600; ++y)
                for (int x = 0; x < 600; ++x)
                    if (qAlpha(img.pixel(x, y)) > 128 && qRed(img.pixel(x, y)) > 200) ++red;
            QVERIFY2(red > 0, qPrintable(o["id"].toString()));
            QSizeF fit = r.defaultSize().scaled(QSize(cell - 20, cell - 20), Qt::KeepAspectRatio);
            QRectF cellRect((i % cols) * cell + (cell - fit.width()) / 2, (i / cols) * cell + (cell - fit.height()) / 2, fit.width(), fit.height());
            r.render(&sp, cellRect);
            ++i;
        }
        sp.end();
        if (qEnvironmentVariableIsSet("NI_DUMP")) sheet.save(qEnvironmentVariable("NI_DUMP") + "/decorations.png");
        for (auto it = groups.begin(); it != groups.end(); ++it) QVERIFY2(it.value() >= 3, qPrintable(it.key()));
    }
    void test_texturesValid() {
        const QString dir = QString(NI_ASSETS_DIR) + "/textures/";
        const auto idx = readIndex(dir + "index.json");
        QVERIFY(idx.size() >= 6);
        for (const auto& v : idx) {
            QImage t(dir + v.toObject()["id"].toString() + ".jpg");
            QCOMPARE(t.size(), QSize(2048, 2048));
        }
    }
};
QTEST_GUILESS_MAIN(TestAssetsDecor)
#include "test_assets_decor.moc"
