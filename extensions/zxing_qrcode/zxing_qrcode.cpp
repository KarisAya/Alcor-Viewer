#include <ZXing/ReadBarcode.h>
#include <alcor/plugin.h>

#include <QClipboard>
#include <QDesktopServices>
#include <QGuiApplication>
#include <QPainter>
#include <QPolygonF>
#include <QThreadPool>
#include <QTimer>
#include <QTranslator>
#include <QUrl>
#include <QtConcurrentRun>
#include <utility>

namespace {

struct QrCode {
    QPolygonF corners;
    QString content;
};

QList<QrCode> readCodes(QImage image, QSize mediaSize) {
    // ZXing limits each dimension to 16 bits, including for long screenshots.
    constexpr int maxSide = 65535;
    if(image.width() > maxSide || image.height() > maxSide)
        image = image.scaled(maxSide, maxSide, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    if(image.isNull()) return {};

    QImage gray;
    if(image.hasAlphaChannel()) {
        // Keep both dark and light modules visible on a transparent background.
        gray = QImage(image.size(), QImage::Format_Grayscale8);
        if(gray.isNull()) return {};
        gray.fill(128);
        QPainter painter(&gray);
        painter.drawImage(gray.rect(), image);
    } else {
        gray = image.convertToFormat(QImage::Format_Grayscale8);
        if(gray.isNull()) return {};
    }

    const ZXing::ImageView view(gray.constBits(), gray.width(), gray.height(), ZXing::ImageFormat::Lum, int(gray.bytesPerLine()));
    ZXing::ReaderOptions options;
    options.setFormats(ZXing::BarcodeFormat::QRCode);
    const auto sx = qreal(mediaSize.width()) / gray.width();
    const auto sy = qreal(mediaSize.height()) / gray.height();
    QList<QrCode> codes;
    for(const auto& barcode : ZXing::ReadBarcodes(view, options)) {
        if(!barcode.isValid()) continue;
        auto content = QString::fromStdString(barcode.text(ZXing::TextMode::Plain));
        if(content.isEmpty()) continue;
        QPolygonF corners;
        for(const auto& point : barcode.position()) corners.append({(point.x + 0.5) * sx, (point.y + 0.5) * sy});
        codes.append({std::move(corners), std::move(content)});
    }
    return codes;
}

}  // namespace

class QrCodePlugin final : public QObject, public Alcor::Plugin {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID ALCOR_PLUGIN_IID FILE "plugin.json")
    Q_INTERFACES(Alcor::Plugin)

public:
    QrCodePlugin() {
        m_pool.setMaxThreadCount(1);
        m_delay.setSingleShot(true);
        m_delay.setInterval(150);
        connect(&m_delay, &QTimer::timeout, this, [this] {
            if(current(m_tag)) m_host->requestImage(m_tag);
        });
    }

    void activate(Alcor::Host& host, Alcor::PluginRegistry& registry) override {
        m_host = &host;
        registry.modes = {Alcor::MediaMode::StillImage};
        (void)m_translator.load(":/org.alcorviewer.zxing_qrcode/i18n/zxing_qrcode_" + host.uiLanguage() + ".qm");
    }

    void deactivate() override {
        clear();
        m_host = nullptr;
    }

    void onEvent(Alcor::Event event, const Alcor::Media& media) override {
        if(event == Alcor::Event::Changed || event == Alcor::Event::Ready) clear();
        if(event == Alcor::Event::Ready && media.isStillImage()) {
            m_serial = media.serial;
            m_delay.start();
        }
    }

    void imageReady(quint64 tag, const QImage& image, const QString& error) override {
        if(!current(tag) || !error.isEmpty() || image.isNull()) return;
        QtConcurrent::run(&m_pool, &readCodes, image, m_host->media().pixelSize)
            .then(this,
                [this, tag](QList<QrCode> codes) {
                    if(!current(tag) || codes.isEmpty()) return;
                    m_codes = std::move(codes);
                    // Refresh the cursor even if the mouse has not moved since the image loaded.
                    m_host->invalidate();
                })
            .onFailed(this, [this, tag] {
                if(current(tag)) m_host->notify(text(QT_TR_NOOP("Could not read QR codes in this image.")));
            });
    }

    std::optional<Qt::CursorShape> cursor(QPointF point) const override {
        if(!contentAt(point).isEmpty()) return Qt::PointingHandCursor;
        return {};
    }

    bool doubleClick(QPointF point) override {
        const auto content = contentAt(point);
        if(content.isEmpty()) return false;

        const QUrl url(content.trimmed(), QUrl::StrictMode);
        if(url.isValid() && !url.host().isEmpty() && (url.scheme() == "http" || url.scheme() == "https")) {
            if(!QDesktopServices::openUrl(url)) m_host->notify(text(QT_TR_NOOP("Could not open the web page.")));
        } else {
            QGuiApplication::clipboard()->setText(content);
            m_host->notify(text(QT_TR_NOOP("QR code content copied to the clipboard")));
        }
        return true;
    }

private:
    QString contentAt(QPointF point) const {
        for(const auto& code : m_codes) {
            if(code.corners.containsPoint(point, Qt::OddEvenFill)) return code.content;
        }
        return {};
    }

    QString text(const char* source) const {
        const auto translated = m_translator.translate(staticMetaObject.className(), source);
        return translated.isEmpty() ? QString::fromUtf8(source) : translated;
    }

    bool current(quint64 tag) const {
        if(!m_host || tag != m_tag) return false;
        const auto media = m_host->media();
        return media.isStillImage() && media.serial == m_serial;
    }

    void clear() {
        ++m_tag;
        m_delay.stop();
        m_pool.clear();
        m_codes.clear();
    }

    Alcor::Host* m_host = nullptr;
    QTranslator m_translator;
    QTimer m_delay;
    QThreadPool m_pool;
    QList<QrCode> m_codes;
    quint64 m_serial = 0;
    quint64 m_tag = 0;
};

#include "zxing_qrcode.moc"
