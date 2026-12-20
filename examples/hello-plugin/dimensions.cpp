#include <alcor/plugin.h>
#include <QFontMetricsF>
#include <algorithm>

class Dimensions final : public QObject, public Alcor::Plugin {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID ALCOR_PLUGIN_IID FILE "plugin.json")
    Q_INTERFACES(Alcor::Plugin)

public:
    void activate(Alcor::Host &host) override { m_host = &host; }
    void deactivate() override
    {
        m_shown = false;
        m_host = nullptr;
        m_center = {0.5, 0.5};
    }

    void execute(const QString &, bool checked) override
    {
        m_shown = checked;
        if (checked) {
            m_center = {0.5, 0.5};
            m_host->notify(label(m_host->media()) + QStringLiteral("   ·   拖动标注可移动位置"));
        }
        m_host->invalidate();
    }

    void onEvent(Alcor::Event event, const Alcor::Media &) override
    {
        if (event == Alcor::Event::Changed)
            m_center = {0.5, 0.5};
    }

    void paint(QPainter &p, const Alcor::Media &media) override
    {
        if (!m_shown || !media.isImage())
            return;
        const auto rect = bounds(media);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(QColor(127, 224, 222), 0));
        p.setBrush(QColor(11, 33, 43, 225));
        p.drawRoundedRect(rect, rect.height() / 5, rect.height() / 5);
        const QString text = label(media);
        p.setPen(Qt::white);
        QFont font = p.font();
        font.setPixelSize(24);
        font.setWeight(QFont::DemiBold);
        p.setFont(font);
        const QFontMetricsF metrics(font);
        const qreal scale = std::min(rect.width() * 0.86 / metrics.horizontalAdvance(text),
                                     rect.height() * 0.75 / metrics.height());
        p.translate(rect.center());
        p.scale(scale, scale);
        p.drawText(QRectF(-250, -30, 500, 60), Qt::AlignCenter, text);
    }

    std::optional<Qt::CursorShape> cursor(QPointF pos) const override
    {
        if (m_shown && bounds(m_host->media()).contains(pos))
            return Qt::SizeAllCursor;
        return {};
    }
    bool press(QPointF pos) override
    {
        if (!cursor(pos))
            return false;
        m_offset = bounds(m_host->media()).center() - pos;
        return true;
    }
    void drag(QPointF pos) override
    {
        const auto media = m_host->media();
        const auto box = bounds(media);
        const auto size = media.pixelSize;
        const qreal x = box.width() / (2 * size.width());
        const qreal y = box.height() / (2 * size.height());
        const auto point = pos + m_offset;
        m_center = {std::clamp(point.x() / size.width(), x, 1 - x),
                    std::clamp(point.y() / size.height(), y, 1 - y)};
        m_host->invalidate(box.united(bounds(media)).adjusted(-2, -2, 2, 2));
    }

private:
    static QString label(const Alcor::Media &media)
    {
        return QStringLiteral("%1 × %2 px").arg(media.pixelSize.width()).arg(media.pixelSize.height());
    }
    QRectF bounds(const Alcor::Media &media) const
    {
        const auto size = media.pixelSize;
        const qreal w = std::min(size.width() * 0.82, size.height() * 3.5);
        const qreal width = std::min(w, std::max(180.0, size.width() * 0.24));
        QRectF box(0, 0, width, width / 4.6);
        box.moveCenter({m_center.x() * size.width(), m_center.y() * size.height()});
        return box;
    }
    Alcor::Host *m_host = nullptr;
    bool m_shown = false;
    QPointF m_center{0.5, 0.5};
    QPointF m_offset;
};

#include "dimensions.moc"
