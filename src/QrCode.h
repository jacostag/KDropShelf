#pragma once

#include <QString>

namespace QrCode {

QString renderToDataUrl(const QString &text, int scale = 6, int quietZone = 4);

} // namespace QrCode
