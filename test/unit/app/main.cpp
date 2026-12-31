#include <QtQuickTest/quicktest.h>

#include <QFont>
#include <QGuiApplication>
#include <QObject>

namespace {
class Setup : public QObject {
	Q_OBJECT

public slots:

	/// Qt Quick Test calls this before it loads any QML.
	static void applicationAvailable() {
#ifdef Q_OS_WIN
		// Without a screen Qt does not know which font Windows uses.
		QGuiApplication::setFont(QFont(QStringLiteral("Segoe UI"), 9));
#endif
	}
};
} // namespace

QUICK_TEST_MAIN_WITH_SETUP(universe_simulation_ui, Setup)

#include "main.moc"
