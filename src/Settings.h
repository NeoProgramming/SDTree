#pragma once
#include <QString>

#define SETTINGS_LIST	\
	X(repeatCount,	int,	 10)\
	X(baseSeed,		int,	 -1)\
	X(seedDelta,	int,	 1)\
	X(width,		int,	 1024)\
	X(height,		int,	 1024)\
	X(steps,		int,	 20)\
	X(cfgScale,		double,  3.5)\
	X(outPath,		QString, "./output")\
	X(serverBase,   QString, "http://127.0.0.1:1234")\
	X(initImagePath,QString, "")\
	X(maskImagePath,QString, "")\
	X(strength,		double,  0.75)\
	X(treeFontName, QString, "Consolas")\
	X(treeFontSize, int, 12)\
	X(editFontName, QString, "Consolas")\
	X(editFontSize, int, 14)\
	X(serverPath,   QString, "")\
	X(lastProjectPath, QString, "")\
	X(outFormat,    QString, "png")\
	X(outQuality,   int, 90)\
	X(saveMdp,      bool, true)\
	X(saveMetadata, bool, true)\
	X(filePrefix,   QString, "")

struct Settings
{
	void loadSettings();
	void saveSettings();

#define X(var, type, def)  type var = def;
	SETTINGS_LIST
#undef X
};

