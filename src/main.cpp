#include "MainWindow.h"
#include <QtWidgets/QApplication>
#include <QCommandLineParser>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

	QCommandLineParser parser;
	parser.setApplicationDescription("SD Tree");
	parser.addHelpOption();

	QCommandLineOption editOpt(
		QStringList() << "e" << "edit",
		"Open image for editing (img2img).",
		"path");
	parser.addOption(editOpt);
	parser.process(app);

    MainWindow w;
	if (parser.isSet(editOpt)) {
		const QString path = parser.value(editOpt);
		w.openImageForEditing(path);
	}
    w.show();
    return app.exec();
}
