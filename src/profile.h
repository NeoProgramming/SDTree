#pragma once

#include <QString>
#include <QStringList>

// profile.h
struct LaunchProfile {
	QString name;
	QString program;        // путь к sd-server.exe (может быть общим)
	QStringList arguments;  // всё, что идёт после exe
};
