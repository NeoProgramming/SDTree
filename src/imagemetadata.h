// imagemetadata.h
#pragma once

#include <QString>
#include <QImage>
#include "generation.h"

class ImageMeta
{
public:
    // Build the textual metadata from a task.
    static QString serialize(const GenerationTask &task);

    // Parse textual metadata back into a task. Missing fields keep defaults.
    static bool parse(const QString &text, GenerationTask &out);

    // --- write ---
    // Write image to path with metadata embedded according to task.params.
    // Returns false on I/O error.
    static bool save(const QImage &img, const QString &path, const GenerationTask &task);

    // --- read ---
    // Read metadata text from an image file (PNG or JPEG).
    // Returns empty string if none found.
    static QString readText(const QString &path);

    // Convenience: read metadata and fill a GenerationTask.
    static bool load(const QString &path, GenerationTask &out);

private:
	// --- PNG ---
    static bool    savePng(const QImage &img, const QString &path, const GenerationTask &task);
    static QString readPngText(const QString &path);

	// --- JPEG ---
    static bool    saveJpeg(const QImage &img, const QString &path, const GenerationTask &task);
    static QString readJpegText(const QString &path);

	// --- JPEG / EXIF internals ---
	// Build an APP1 segment carrying ImageDescription + UserComment.
	static QByteArray buildExifApp1(const QByteArray &userCommentWithHeader, const QByteArray &imageDescription);
	// Locate and return the raw UserComment payload (with 8-byte charset
	// header) from JPEG bytes. Empty if not found.
	static QByteArray extractUserCommentRaw(const QByteArray &jpeg);
	// Locate tag 0x9286 inside a TIFF block, return raw payload.
	static QByteArray parseTiffUserCommentRaw(const QByteArray &tiff);
	// Decode raw UserComment (with charset header) into a QString.
	static QString    decodeUserComment(const QByteArray &raw);

	// --- PNG internals ---
	static QString readPngTextRaw(const QString &path);

//	static QByteArray parseTiffUserComment(const QByteArray &tiff);
//	static QByteArray extractUserComment(const QByteArray &jpeg);	
};
