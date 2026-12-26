#include <QApplication>
#include <QImage>
#include <QtGlobal>

#if !defined(_M_X64)
#error The Qt link probe requires an MSVC x64 target.
#endif

static_assert(sizeof(void*) == 8);
static_assert(QT_VERSION == QT_VERSION_CHECK(5, 13, 2));

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    const QImage image(1, 1, QImage::Format_RGB32);
    return image.isNull() || qVersion()[0] == '\0';
}
