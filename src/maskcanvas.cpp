#include "maskcanvas.h"

#include <QPainter>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QRadialGradient>
#include <QScrollArea>
#include <QScrollBar>
#include <QDebug>
#include <algorithm>

MaskCanvas::MaskCanvas(QWidget *parent) : QWidget(parent)
{
    setAttribute(Qt::WA_OpaquePaintEvent, true);
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
	setAutoFillBackground(false);
	setMinimumSize(200, 200);
}

void MaskCanvas::setBaseImage(const QImage &img)
{
	m_baseImage = img;
	if (m_maskImage.size() != img.size()) {
		m_maskImage = QImage(img.size(), QImage::Format_Grayscale8);
		m_maskImage.fill(0);   // black = keep original
	}
	setFixedSize(img.size());
	update();
}

void MaskCanvas::setMaskImage(const QImage &mask)
{
	if (m_baseImage.isNull() || mask.size() != m_baseImage.size()) {
		// reset to black of base size
		if (!m_baseImage.isNull()) {
			m_maskImage = QImage(m_baseImage.size(), QImage::Format_Grayscale8);
			m_maskImage.fill(0);
		}
		else {
			m_maskImage = QImage();
		}
	}
	else {
		m_maskImage = mask.convertToFormat(QImage::Format_Grayscale8);
	}
	update();
}

void MaskCanvas::setBrushRadii(int inner, int outer)
{
	m_rInner = std::max(0, inner);
	m_rOuter = std::max(m_rInner + 1, outer);
	update();
}

void MaskCanvas::setEraser(bool eraser)
{
	m_eraser = eraser;
}

void MaskCanvas::setBrushGray(int gray)
{
	m_brushGray = std::clamp(gray, 0, 255);
}

void MaskCanvas::setEraserGray(int gray)
{
	m_eraserGray = std::clamp(gray, 0, 255);
}

void MaskCanvas::setOpacity(double opacity)
{
	m_opacity = std::clamp(opacity, 0.0, 1.0);
	update();
}

void MaskCanvas::fillMask(int gray)
{
    if (m_maskImage.isNull()) return;
    m_maskImage.fill(std::clamp(gray, 0, 255));
    update();
    emit maskChanged();
}

void MaskCanvas::clearMask()
{
    fillMask(0);
}

void MaskCanvas::paintEvent(QPaintEvent *)
{
	QPainter painter(this);
	painter.fillRect(rect(), QColor(40, 40, 40));

	if (m_baseImage.isNull())
		return;

	painter.setOpacity(1.0);
	painter.drawImage(0, 0, m_baseImage);
	painter.setOpacity(m_opacity);
	painter.drawImage(0, 0, m_maskImage);
	painter.setOpacity(1.0);

	if (m_cursorInside) {
		painter.setBrush(Qt::NoBrush);
		painter.setPen(QPen(Qt::blue, 1, Qt::SolidLine));
		painter.drawEllipse(m_cursorPos, m_rInner, m_rInner);
		painter.setPen(QPen(Qt::red, 1, Qt::SolidLine));
		painter.drawEllipse(m_cursorPos, m_rOuter, m_rOuter);
	}
}

void MaskCanvas::drawBrushStamp(const QPointF &center)
{
	if (m_maskImage.isNull() || m_rOuter <= 0)
		return;

	QPainter p(&m_maskImage);
	p.setRenderHint(QPainter::Antialiasing, true);
	p.setCompositionMode(m_eraser 
		? QPainter::CompositionMode_Darken
		: QPainter::CompositionMode_Lighten);

	const double rOut = m_rOuter;
	const double ratio = std::clamp(double(m_rInner) / rOut, 0.0, 1.0);
	const int target = m_eraser ? m_eraserGray : m_brushGray;
	const QColor baseColor(target, target, target);
	const QColor edgeColor = m_eraser ? QColor(255, 255, 255) : QColor(0, 0, 0);

    QRadialGradient grad(center, rOut);
    grad.setColorAt(0.0, baseColor);
    grad.setColorAt(ratio, baseColor);
    grad.setColorAt(1.0, edgeColor);

	p.setPen(Qt::NoPen);
	p.setBrush(grad);
	p.drawEllipse(center, rOut, rOut);
}

QSize MaskCanvas::sizeHint() const
{
	if (!m_baseImage.isNull())
		return m_baseImage.size();
	return QSize(512, 512);
}


void MaskCanvas::mousePressEvent(QMouseEvent *e)
{
	if (e->button() == Qt::RightButton) {
		m_panning = true;
		m_lastPos = e->pos();
		setCursor(Qt::ClosedHandCursor);
		return;
	}
	if (e->button() != Qt::LeftButton || m_baseImage.isNull())
		return;
	m_drawing = true;
	m_lastPos = e->pos();
	drawBrushStamp(m_lastPos);
	update();
	emit maskChanged();
}

void MaskCanvas::mouseMoveEvent(QMouseEvent *e)
{
	m_cursorPos = e->pos();
	m_cursorInside = true;

	if (m_panning && (e->buttons() & Qt::RightButton)) {
		// pan the scroll area: convert delta to scrollbar values
		if (auto *area = qobject_cast<QScrollArea*>(parentWidget())) {
			const QPoint delta = (e->pos() - m_lastPos).toPoint();
			area->horizontalScrollBar()->setValue(
				area->horizontalScrollBar()->value() - delta.x());
			area->verticalScrollBar()->setValue(
				area->verticalScrollBar()->value() - delta.y());
		}
		m_lastPos = e->pos();
		return;
	}

	if (m_drawing && (e->buttons() & Qt::LeftButton) && !m_maskImage.isNull()) {
		const QPointF cur = e->pos();
		QLineF line(m_lastPos, cur);
		const double len = line.length();
		const double step = std::max(1.0, m_rOuter * 0.1);
		if (len > 0.0) {
			for (double d = 0.0; d <= len; d += step)
				drawBrushStamp(line.pointAt(d / len));
		}
		drawBrushStamp(cur);
		m_lastPos = cur;
		update();
		emit maskChanged();
	}
	else {
		update();
	}
}

void MaskCanvas::mouseReleaseEvent(QMouseEvent *e)
{
	if (e->button() == Qt::RightButton) {
		m_panning = false;
		unsetCursor();
		return;
	}
	if (e->button() == Qt::LeftButton)
		m_drawing = false;
}

void MaskCanvas::leaveEvent(QEvent *e)
{
	m_cursorInside = false;
	m_drawing = false;
	update();
	QWidget::leaveEvent(e);
}

void MaskCanvas::wheelEvent(QWheelEvent *e)
{
	const int delta = (e->angleDelta().y() > 0) ? 5 : -5;
	qDebug() << delta;

	if (!(e->modifiers() & (Qt::ShiftModifier | Qt::ControlModifier))) {
		// proportional scaling of both
		const double factor = (delta > 0) ? 1.1 : 1.0 / 1.1;
		int newInner = std::max(0, int(std::round(m_rInner * factor)));
		int newOuter = std::max(newInner + 1, int(std::round(m_rOuter * factor)));
		m_rInner = newInner;
		m_rOuter = newOuter;
		emit brushRadiiChanged(m_rInner, m_rOuter);
		e->accept();
		update();
		return;
	}
	if (e->modifiers() & Qt::ShiftModifier) {
		// outer only, >= inner+1
		int newOuter = std::max(m_rInner + 1, m_rOuter + delta);
		m_rOuter = newOuter;
		emit brushRadiiChanged(m_rInner, m_rOuter);
		e->accept();
		update();
		return;
	}
	if (e->modifiers() & Qt::ControlModifier) {
		// inner only, < outer
		int newInner = std::max(0, m_rInner + delta);
		if (newInner >= m_rOuter) newInner = m_rOuter - 1;
		m_rInner = newInner;
		emit brushRadiiChanged(m_rInner, m_rOuter);
		e->accept();
		update();
		return;
	}
	e->ignore();
}

int MaskCanvas::activeGray() const
{
	return m_eraser ? m_eraserGray : m_brushGray;
}





