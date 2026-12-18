#include <QCoreApplication>
#include <QCommandLineParser>
#include <QImage>
#include <QFileInfo>
#include <QTextStream>
#include <QDebug>

#include "../src/imagemetadata.h"
#include "../src/generation.h"   // GenerationTask, GenerationParams

int main(int argc, char *argv[])
{
	QCoreApplication app(argc, argv);
	app.setApplicationName("metatest");
	app.setApplicationVersion("1.0");

	QCommandLineParser parser;
	parser.setApplicationDescription(
		"Read/write SD metadata embedded in PNG or JPEG images.");
	parser.addHelpOption();
	parser.addVersionOption();

	// positional: image file
	parser.addPositionalArgument("image", "PNG or JPEG file to inspect/modify.");

	// optional: write prompt / comment
	QCommandLineOption promptOpt(
		QStringList() << "p" << "prompt",
		"Set positive prompt and write metadata.",
		"text");
	QCommandLineOption negOpt(
		QStringList() << "n" << "negative",
		"Set negative prompt (optional, default empty).",
		"text");
	QCommandLineOption commentOpt(
		QStringList() << "c" << "comment",
		"Set user comment.",
		"text");
	QCommandLineOption seedOpt(
		QStringList() << "s" << "seed",
		"Set base seed (default -1).",
		"number");
	QCommandLineOption widthOpt(QStringList() << "W" << "width", "Set width.", "px");
	QCommandLineOption heightOpt(QStringList() << "H" << "height", "Set height.", "px");
	QCommandLineOption stepsOpt(QStringList() << "t" << "steps", "Set steps.", "n");
	QCommandLineOption cfgOpt(QStringList() << "g" << "cfg", "Set cfg scale.", "x");
	QCommandLineOption formatOpt(
		QStringList() << "f" << "format",
		"Force output format when writing: png or jpg.",
		"fmt");

	parser.addOption(promptOpt);
	parser.addOption(negOpt);
	parser.addOption(commentOpt);
	parser.addOption(seedOpt);
	parser.addOption(widthOpt);
	parser.addOption(heightOpt);
	parser.addOption(stepsOpt);
	parser.addOption(cfgOpt);
	parser.addOption(formatOpt);

	parser.process(app);

	const QStringList pos = parser.positionalArguments();
	if (pos.isEmpty()) {
		QTextStream(stderr) << "Error: image path is required.\n";
		parser.showHelp(1);
	}
	const QString imagePath = pos.first();

	QFileInfo fi(imagePath);
	if (!fi.exists()) {
		QTextStream(stderr) << "Error: file not found: " << imagePath << "\n";
		return 1;
	}

	QTextStream out(stdout);

	// ---- READ ----
	GenerationTask task;
	const bool hasMeta = ImageMeta::load(imagePath, task);

	out << "=== Metadata for " << imagePath << " ===\n";
	if (!hasMeta) {
		out << "(no embedded metadata found)\n";
	}
	else {
		out << "positive:    " << task.posPrompt << "\n";
		out << "negative:    " << task.negPrompt << "\n";
		out << "width:       " << task.params.width << "\n";
		out << "height:      " << task.params.height << "\n";
		out << "steps:       " << task.params.steps << "\n";
		out << "cfgScale:    " << task.params.cfgScale << "\n";
		out << "seed:        " << task.params.baseSeed << "\n";
		out << "seedDelta:   " << task.params.seedDelta << "\n";
		out << "repeatCount: " << task.params.repeatCount << "\n";
		out << "format:      " << task.params.outputFormat << "\n";
		out << "comment:     " << task.params.comment << "\n";
		if (!task.params.initImagePath.isEmpty())
			out << "initImage:   " << task.params.initImagePath << "\n";
		if (!task.params.maskImagePath.isEmpty())
			out << "maskImage:   " << task.params.maskImagePath << "\n";
	}

	// ---- WRITE (only if prompt or comment given) ----
	const bool wantWrite = parser.isSet(promptOpt) || parser.isSet(commentOpt);
	if (!wantWrite)
		return 0;

	// Start from what we read, or defaults
	if (!hasMeta) {
		task.posPrompt.clear();
		task.negPrompt.clear();
	}

	if (parser.isSet(promptOpt))
		task.posPrompt = parser.value(promptOpt);
	if (parser.isSet(negOpt))
		task.negPrompt = parser.value(negOpt);
	if (parser.isSet(commentOpt))
		task.params.comment = parser.value(commentOpt);
	if (parser.isSet(seedOpt))
		task.params.baseSeed = parser.value(seedOpt).toLongLong();
	if (parser.isSet(widthOpt))
		task.params.width = parser.value(widthOpt).toInt();
	if (parser.isSet(heightOpt))
		task.params.height = parser.value(heightOpt).toInt();
	if (parser.isSet(stepsOpt))
		task.params.steps = parser.value(stepsOpt).toInt();
	if (parser.isSet(cfgOpt))
		task.params.cfgScale = parser.value(cfgOpt).toDouble();

	// Determine format: explicit or from file extension
	QString fmt = parser.isSet(formatOpt)
		? parser.value(formatOpt).toLower()
		: fi.suffix().toLower();
	if (fmt == "jpeg") fmt = "jpg";
	if (fmt != "jpg") fmt = "png";
	task.params.outputFormat = fmt;

	QImage img(imagePath);
	if (img.isNull()) {
		QTextStream(stderr) << "Error: cannot load image: " << imagePath << "\n";
		return 1;
	}

	if (!ImageMeta::save(img, imagePath, task)) {
		QTextStream(stderr) << "Error: cannot write metadata.\n";
		return 1;
	}

	out << "\nMetadata written to " << imagePath << "\n";
	return 0;
}