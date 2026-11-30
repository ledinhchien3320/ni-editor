#include <QApplication>
#include <QMainWindow>

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    QApplication::setOrganizationName("Namitaly");
    QApplication::setApplicationName("NI Editor");
    QMainWindow w;
    w.setWindowTitle("NI Editor");
    w.resize(1400, 900);
    w.show();
    return app.exec();
}
