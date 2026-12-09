#pragma once

#include <QImage>
#include <QString>

namespace QrCode {

QImage renderToImage(const QString &text, int scale = 6, int quietZone = 4);
QString renderToDataUrl(const QString &text, int scale = 6, int quietZone = 4);

} // namespace QrCode
