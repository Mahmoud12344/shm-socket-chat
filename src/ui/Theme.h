#pragma once

class QApplication;
class QIcon;

namespace Theme {
void apply(QApplication& app);
QIcon presenceIcon(bool online);
}
