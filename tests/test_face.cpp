#include <QtTest>
#include "face_detector.h"

using namespace ni;

class TestFace : public QObject {
    Q_OBJECT
private slots:
    void test_focusNoFaces() { QCOMPARE(focusPoint({}), QPointF(0.5, 0.4)); }
    void test_focusUnion() {
        // union = (0.2,0.2)-(0.6,0.5): center (0.4, 0.35), shifted up by 10% of height 0.3 -> 0.32
        QPointF f = focusPoint({QRectF(0.2, 0.2, 0.1, 0.1), QRectF(0.5, 0.4, 0.1, 0.1)});
        QVERIFY(qAbs(f.x() - 0.4) < 1e-9);
        QVERIFY(qAbs(f.y() - 0.32) < 1e-9);
    }
    void test_detectsFace() {
        FaceDetector d;
        QString err;
        QVERIFY2(d.load(QString(NI_ASSETS_DIR) + "/models/face_detection_yunet_2023mar.onnx", &err), qPrintable(err));
        QImage img(QString(NI_TEST_DATA) + "/face_portrait.jpg");
        QVERIFY(!img.isNull());
        const auto faces = d.detect(img);
        QVERIFY(!faces.isEmpty());
        QVERIFY2(QRectF(0.30, 0.10, 0.30, 0.30).contains(faces.first().center()),
                 qPrintable(QString("%1,%2").arg(faces.first().center().x()).arg(faces.first().center().y())));
    }
    void test_missingModelGraceful() {
        FaceDetector d;
        QString err;
        QVERIFY(!d.load("/nope.onnx", &err));
        QVERIFY(!err.isEmpty());
        QVERIFY(d.detect(QImage(100, 100, QImage::Format_RGB32)).isEmpty());
    }
    void test_sharedDetectorWorks() {
        QImage img(QString(NI_TEST_DATA) + "/face_portrait.jpg");
        QVERIFY(!sharedFaceDetector().detect(img).isEmpty());
    }
};
QTEST_GUILESS_MAIN(TestFace)
#include "test_face.moc"
