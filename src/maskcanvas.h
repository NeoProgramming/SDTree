#pragma once

#include <QWidget>
#include <QImage>
#include <QPoint>
#include <QPointF>

class QScrollArea;

class MaskCanvas : public QWidget
{
	Q_OBJECT
public:
	explicit MaskCanvas(QWidget *parent = nullptr);

	void setBaseImage(const QImage &img);
	void setMaskImage(const QImage &mask);   // same size as base
	QImage maskImage() const { return m_maskImage; }

	void setBrushRadii(int inner, int outer);
	void setEraser(bool eraser);
	void setBrushGray(int gray);          // 0..255
	void setEraserGray(int gray);          // 0..255
	void setOpacity(double opacity);  // 0.0..1.0
	
	void fillMask(int gray);                   // whole mask = gray
	void clearMask();                          // fill with 0
		
	QSize sizeHint() const override;
	int activeGray() const;
public:
	void setScrollArea(QScrollArea *area) { m_scrollArea = area; }

signals:
	void maskChanged();
	void brushRadiiChanged(int inner, int outer);   // emitted when wheel changes them

protected:
	void paintEvent(QPaintEvent *event) override;
	void mousePressEvent(QMouseEvent *event) override;
	void mouseMoveEvent(QMouseEvent *event) override;
	void mouseReleaseEvent(QMouseEvent *event) override;
	void wheelEvent(QWheelEvent *event) override;
	void leaveEvent(QEvent *event) override;
		
private:
	void drawBrushStamp(const QPointF &center);
		
	QImage m_baseImage;
	QImage m_maskImage;         // Format_Grayscale8
	
	int m_rInner = 50;
	int m_rOuter = 100;
	bool m_eraser = true;
	int m_brushGray = 255;   // brush target (center of Lighten gradient)
	int m_eraserGray = 0;     // eraser target (center of Darken gradient)
	double m_opacity = 0.5;

	bool m_drawing = false;
	bool   m_panning = false;
	QPointF m_cursorPos;
	QPointF m_lastPos;
	bool m_cursorInside = false;

	QScrollArea *m_scrollArea = nullptr;
};