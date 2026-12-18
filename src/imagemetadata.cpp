// imagemetadata.cpp
#include "imagemetadata.h"
#include <QImageWriter>
#include <QImageReader>
#include <QFile>
#include <QDataStream>
#include <QRegularExpression>

QString ImageMeta::serialize(const GenerationTask &task)
{
    const auto &p = task.params;
    QString s;
    s += "positive: " + task.posPrompt + "\n";
    s += "negative: " + task.negPrompt + "\n";
    s += "width: "    + QString::number(p.width) + "\n";
    s += "height: "   + QString::number(p.height) + "\n";
    s += "steps: "    + QString::number(p.steps) + "\n";
    s += "cfgScale: " + QString::number(p.cfgScale) + "\n";
    s += "seed: "     + QString::number(p.baseSeed) + "\n";
    s += "seedDelta: "+ QString::number(p.seedDelta) + "\n";
    s += "repeatCount: " + QString::number(p.repeatCount) + "\n";
    s += "mode: " + QString(p.initImagePath.isEmpty() ? "txt2img" : "img2img") + "\n";
    if (!p.initImagePath.isEmpty())
        s += "initImage: " + p.initImagePath + "\n";
    if (!p.maskImagePath.isEmpty())
        s += "maskImage: " + p.maskImagePath + "\n";
    if (p.strength != 0.75)
        s += "strength: " + QString::number(p.strength) + "\n";
    if (!p.comment.isEmpty())
        s += "comment: " + p.comment + "\n";
    s += "format: " + p.outputFormat + "\n";
    return s;
}

bool ImageMeta::parse(const QString &text, GenerationTask &out)
{
    if (text.isEmpty())
        return false;

    // Parse "key: value" lines. Values may contain ':' (prompts do),
    // so split on the FIRST ": " only.
    QMap<QString, QString> map;
    const QStringList lines = text.split('\n', Qt::SkipEmptyParts);
    for (const QString &line : lines) {
        const int idx = line.indexOf(": ");
        if (idx < 0) continue;
        const QString key = line.left(idx).trimmed();
        const QString val = line.mid(idx + 2).trimmed();
        map[key] = val;
    }

    auto &p = out.params;
    out.posPrompt      = map.value("positive");
    out.negPrompt      = map.value("negative");
    p.width            = map.value("width",   "512").toInt();
    p.height           = map.value("height",  "512").toInt();
    p.steps            = map.value("steps",   "20").toInt();
    p.cfgScale         = map.value("cfgScale","7.0").toDouble();
    p.baseSeed         = map.value("seed",    "-1").toLongLong();
    p.seedDelta        = map.value("seedDelta","0").toLongLong();
    p.repeatCount      = map.value("repeatCount","1").toInt();
    const QString mode = map.value("mode", "txt2img");
    if (mode == "img2img") {
        p.initImagePath = map.value("initImage");
        p.maskImagePath = map.value("maskImage");
        p.strength      = map.value("strength", "0.75").toDouble();
    }
    p.comment          = map.value("comment");
    p.outputFormat     = map.value("format", "png");

    return !out.posPrompt.isEmpty();
}

///////////////////////////////////////////////////////////////////////
// PNG

bool ImageMeta::savePng(const QImage &img, const QString &path,
	const GenerationTask &task)
{
	QImageWriter w(path, "png");
	if (task.params.saveMetadata) {
		w.setText("parameters", serialize(task));
		if (!task.params.comment.isEmpty())
			w.setText("Description", task.params.comment);
	}
	return w.write(img);
}

QString ImageMeta::readPngText(const QString &path)
{
	// QImageReader::text() returns all text keys; "parameters" is what
	// sd-server and our writer use.

	QImageReader r(path);
	const QString params = r.text("parameters");
	if (!params.isEmpty())
		return params;

	// fallback: combine Description if present
	return r.text("Description");
}

/////////////////////////////////////////////////////////////////////////////////////
// JPG
/*
QByteArray ImageMeta::parseTiffUserComment(const QByteArray &tiff)
{
	if (tiff.size() < 8) return QByteArray();

	QDataStream ds(tiff);
	char order[2];
	ds.readRawData(order, 2);
	const bool le = (order[0] == 'I' && order[1] == 'I');
	ds.setByteOrder(le ? QDataStream::LittleEndian : QDataStream::BigEndian);

	quint16 magic; 
	ds >> magic;
	if (magic != 0x002A) 
		return QByteArray();

	quint32 ifdOffset; 
	ds >> ifdOffset;
	if (ifdOffset + 2 > quint32(tiff.size())) 
		return QByteArray();

	ds.device()->seek(ifdOffset);
	quint16 count; ds >> count;

	for (quint16 i = 0; i < count; ++i) {
		quint16 tag, type;
		quint32 cnt, valueOffset;
		ds >> tag >> type >> cnt >> valueOffset;

		if (tag == 0x9286) {   // UserComment
			// For UNDEFINED, value stored at valueOffset (or inline if <= 4)
			QByteArray data;
			if (cnt <= 4) {
				// inline value in the 4-byte field
				char inlineBuf[4];
				ds.readRawData(inlineBuf, 4);
				data = QByteArray(inlineBuf, cnt);
			}
			else {
				if (valueOffset + cnt > quint32(tiff.size()))
					return QByteArray();
				data = tiff.mid(valueOffset, cnt);
			}
			// strip 8-byte charset header if present
			if (data.size() >= 8) {
				const QByteArray header = data.left(8);
				if (header == QByteArray("ASCII\0\0\0", 8) ||
					header == QByteArray("UNICODE\0", 8)) {
					return data.mid(8);
				}
			}
			return data;
		}
	}
	return QByteArray();
}

// Parse EXIF APP1 from JPEG bytes, return UserComment payload
// (8-byte charset header stripped) or empty if not found.
QByteArray ImageMeta::extractUserComment(const QByteArray &jpeg)
{
	if (jpeg.size() < 4 || (quint8)jpeg[0] != 0xFF || (quint8)jpeg[1] != 0xD8)
		return QByteArray();

	int pos = 2;
	while (pos + 4 <= jpeg.size()) {
		if ((quint8)jpeg[pos] != 0xFF) break;
		const quint8 marker = (quint8)jpeg[pos + 1];
		// APP1 = 0xE1
		if (marker == 0xE1) {
			const quint16 len = (quint16((quint8)jpeg[pos + 2]) << 8) |
				quint16((quint8)jpeg[pos + 3]);
			const int segStart = pos + 4;
			const int segEnd = pos + 2 + len;
			if (segEnd > jpeg.size()) break;

			// payload starts with "Exif\0\0"
			if (segEnd - segStart >= 6 &&
				jpeg.mid(segStart, 6) == QByteArray("Exif\0\0", 6)) {
				const QByteArray tiff = jpeg.mid(segStart + 6, segEnd - segStart - 6);
				return parseTiffUserComment(tiff);
			}
		}
		// move to next segment
		if (marker == 0xD9 || marker == 0xDA) break;   // EOI / SOS: stop
		const quint16 len = (quint16((quint8)jpeg[pos + 2]) << 8) |
			quint16((quint8)jpeg[pos + 3]);
		pos += 2 + len;
	}
	return QByteArray();
}
*/
QByteArray ImageMeta::buildExifApp1(const QByteArray &userCommentWithHeader, const QByteArray &imageDescription)
{
	// TIFF header (little-endian)
	QByteArray tiff;
	QDataStream ts(&tiff, QIODevice::WriteOnly);
	ts.setByteOrder(QDataStream::LittleEndian);
	ts.writeRawData("II", 2);          // little-endian
	ts << quint16(0x002A);             // TIFF magic
	ts << quint32(8);                  // IFD0 offset

	const quint32 entryCount = 2;
	const quint32 ifdSize = 2 + entryCount * 12 + 4;   // 30
	const quint32 valuesOffset = 8 + ifdSize;           // 38

	QByteArray idNull = imageDescription;
	idNull.append('\0');               // ASCII must be null-terminated

	const quint32 ucOffset = valuesOffset;
	const quint32 idOffset = valuesOffset + userCommentWithHeader.size();

	ts << quint16(entryCount);

	// Entry 1: ImageDescription (0x010E), ASCII (2)
	ts << quint16(0x010E);
	ts << quint16(2);
	ts << quint32(idNull.size());
	ts << idOffset;

	// Entry 2: UserComment (0x9286), UNDEFINED (7)
	ts << quint16(0x9286);
	ts << quint16(7);
	ts << quint32(userCommentWithHeader.size());
	ts << ucOffset;

	ts << quint32(0);                  // next IFD offset

	ts.writeRawData(idNull.constData(), idNull.size());
	ts.writeRawData(userCommentWithHeader.constData(),
		userCommentWithHeader.size());

	QByteArray payload = QByteArray("Exif\0\0", 6) + tiff;
	const quint16 len = quint16(payload.size() + 2);

	QByteArray app1;
	app1.append(char(0xFF));
	app1.append(char(0xE1));
	app1.append(char((len >> 8) & 0xFF));
	app1.append(char(len & 0xFF));
	app1.append(payload);
	return app1;
}



// Parse TIFF, find tag 0x9286, return raw bytes (with charset header).
QByteArray ImageMeta::parseTiffUserCommentRaw(const QByteArray &tiff)
{
	if (tiff.size() < 8) return QByteArray();

	QDataStream ds(tiff);
	char order[2];
	ds.readRawData(order, 2);
	const bool le = (order[0] == 'I' && order[1] == 'I');
	ds.setByteOrder(le ? QDataStream::LittleEndian : QDataStream::BigEndian);

	quint16 magic; 
	ds >> magic;
	if (magic != 0x002A) 
		return QByteArray();

	quint32 ifdOffset; 
	ds >> ifdOffset;
	if (ifdOffset + 2 > quint32(tiff.size())) 
		return QByteArray();

	ds.device()->seek(ifdOffset);
	quint16 count; ds >> count;

	for (quint16 i = 0; i < count; ++i) {
		quint16 tag, type;
		quint32 cnt, valueOffset;
		ds >> tag >> type >> cnt >> valueOffset;

		if (tag == 0x9286) {   // UserComment
			if (cnt <= 4) {
				char inlineBuf[4];
				ds.readRawData(inlineBuf, 4);
				return QByteArray(inlineBuf, cnt);
			}
			if (valueOffset + cnt > quint32(tiff.size()))
				return QByteArray();
			return tiff.mid(valueOffset, cnt);
		}
	}
	return QByteArray();
}

// Returns the raw UserComment payload INCLUDING the 8-byte charset header.
QByteArray ImageMeta::extractUserCommentRaw(const QByteArray &jpeg)
{
	if (jpeg.size() < 4 ||
		(quint8)jpeg[0] != 0xFF || (quint8)jpeg[1] != 0xD8)
		return QByteArray();

	int pos = 2;
	while (pos + 4 <= jpeg.size()) {
		if ((quint8)jpeg[pos] != 0xFF) break;
		const quint8 marker = (quint8)jpeg[pos + 1];

		if (marker == 0xD9 || marker == 0xDA) break;   // EOI / SOS

		const quint16 len = (quint16((quint8)jpeg[pos + 2]) << 8) |
			quint16((quint8)jpeg[pos + 3]);
		const int segStart = pos + 4;
		const int segEnd = pos + 2 + len;
		if (segEnd > jpeg.size()) break;

		if (marker == 0xE1 && segEnd - segStart >= 6 &&
			jpeg.mid(segStart, 6) == QByteArray("Exif\0\0", 6)) {
			const QByteArray tiff = jpeg.mid(segStart + 6,
				segEnd - segStart - 6);
			return parseTiffUserCommentRaw(tiff);
		}
		pos += 2 + len;
	}
	return QByteArray();
}

// Decode raw UserComment payload (with 8-byte charset header) to QString.
QString ImageMeta::decodeUserComment(const QByteArray &raw)
{
	if (raw.size() < 8)
		return QString::fromUtf8(raw);

	const QByteArray header = raw.left(8);
	const QByteArray body = raw.mid(8);

	if (header == QByteArray("UNICODE\0", 8)) {
		// EXIF: UTF-16 big-endian
		QString s;
		s.reserve(body.size() / 2);
		for (int i = 0; i + 1 < body.size(); i += 2) {
			const ushort u = (ushort(quint8(body[i])) << 8) |
				ushort(quint8(body[i + 1]));
			s.append(QChar(u));
		}
		return s;
	}
	// ASCII\0\0\0 or anything else: treat as UTF-8 (superset of ASCII)
	return QString::fromUtf8(body);
}

bool ImageMeta::saveJpeg(const QImage &img, const QString &path,
	const GenerationTask &task)
{
	// 1) Save the image itself with the requested quality
	if (!img.save(path, "JPEG", task.params.outputQuality))
		return false;

	// 2) Build metadata payload
	QByteArray uc;
	uc.append("ASCII\0\0\0", 8);              // EXIF UserComment charset header
	uc.append(serialize(task).toUtf8());       // our textual metadata

	const QByteArray desc = task.params.comment.toUtf8();

	// 3) Build APP1 segment
	const QByteArray app1 = buildExifApp1(uc, desc);

	// 4) Insert APP1 right after SOI (FF D8)
	QFile f(path);
	if (!f.open(QIODevice::ReadWrite))
		return false;

	const QByteArray data = f.readAll();
	f.close();

	if (data.size() < 2 ||
		(quint8)data[0] != 0xFF || (quint8)data[1] != 0xD8) {
		return false;   // not a JPEG
	}

	QByteArray out;
	out.reserve(data.size() + app1.size());
	out.append(data.left(2));   // SOI
	out.append(app1);           // APP1
	out.append(data.mid(2));    // rest of the file

	if (!f.open(QIODevice::WriteOnly))
		return false;
	const qint64 written = f.write(out);
	f.close();
	return written == out.size();
}

QString ImageMeta::readJpegText(const QString &path)
{
	QFile f(path);
	if (!f.open(QIODevice::ReadOnly))
		return QString();
	const QByteArray data = f.readAll();
	f.close();

	const QByteArray raw = extractUserCommentRaw(data);
	if (raw.isEmpty())
		return QString();

	return decodeUserComment(raw);
}

QString ImageMeta::readPngTextRaw(const QString &path)
{
	QFile f(path);
	if (!f.open(QIODevice::ReadOnly))
		return QString();
	QByteArray data = f.readAll();
	f.close();

	// PNG signature: 89 50 4E 47 0D 0A 1A 0A
	if (data.size() < 8 || data.left(8) != QByteArray("\x89PNG\r\n\x1a\n", 8))
		return QString();

	int pos = 8;
	while (pos + 8 <= data.size()) {
		const quint32 len = (quint32(quint8(data[pos])) << 24) |
			(quint32(quint8(data[pos + 1])) << 16) |
			(quint32(quint8(data[pos + 2])) << 8) |
			quint32(quint8(data[pos + 3]));
		const QByteArray type = data.mid(pos + 4, 4);
		const QByteArray payload = data.mid(pos + 8, len);

		if (type == "tEXt") {
			const int nullPos = payload.indexOf('\0');
			if (nullPos > 0) {
				const QString key = QString::fromLatin1(payload.left(nullPos));
				if (key == "parameters") {
					// text is Latin-1 per PNG spec; decode as UTF-8 for safety
					return QString::fromUtf8(payload.mid(nullPos + 1));
				}
			}
		}
		// iTXt: keyword\0 compFlag compMethod langTag\0 translatedKey\0 text
		if (type == "iTXt") {
			const int nullPos = payload.indexOf('\0');
			if (nullPos > 0) {
				const QString key = QString::fromLatin1(payload.left(nullPos));
				if (key == "parameters") {
					int p = nullPos + 1;
					if (p + 2 > payload.size()) break;
					const quint8 compFlag = quint8(payload[p]);
					const quint8 compMethod = quint8(payload[p + 1]);
					p += 2;
					// skip language tag
					const int langEnd = payload.indexOf('\0', p);
					if (langEnd < 0) break;
					p = langEnd + 1;
					// skip translated keyword
					const int transEnd = payload.indexOf('\0', p);
					if (transEnd < 0) break;
					p = transEnd + 1;
					QByteArray text = payload.mid(p);
					if (compFlag == 0) {
						return QString::fromUtf8(text);
					}
					// if compressed, you'd need zlib; skip for now
				}
			}
		}
		pos += 12 + len; // 4 len + 4 type + len + 4 crc
	}
	return QString();
}

////////////////////////////////////////////////////////////////////////
// Точка входа: save и load

bool ImageMeta::save(const QImage &img, const QString &path,
	const GenerationTask &task)
{
	const QString fmt = task.params.outputFormat.toLower();
	if (fmt == "jpg" || fmt == "jpeg")
		return saveJpeg(img, path, task);
	return savePng(img, path, task);
}

QString ImageMeta::readText(const QString &path)
{
	const QString pngText = readPngText(path);
	if (!pngText.isEmpty())
		return pngText;

	QFile f(path);
	if (!f.open(QIODevice::ReadOnly))
		return QString();
	const QByteArray data = f.readAll();
	f.close();

	const QByteArray raw = extractUserCommentRaw(data);
	if (raw.isEmpty())
		return QString();

	return decodeUserComment(raw);
}

bool ImageMeta::load(const QString &path, GenerationTask &out)
{
	const QString text = readText(path);
	if (text.isEmpty())
		return false;
	return parse(text, out);
}
