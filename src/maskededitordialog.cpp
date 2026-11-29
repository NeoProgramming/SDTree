#include "maskededitordialog.h"
#include "maskcanvas.h"

#include <QScrollArea>
#include <QSpinBox>
#include <QSlider>
#include <QRadioButton>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QGroupBox>
#include <QButtonGroup>
#include <QFileDialog>
#include <QFileInfo>
#include <QDir>
#include <QMessageBox>
#include <QStyle>

MaskEditorDialog::MaskEditorDialog(QWidget *parent) : QDialog(parent)
{
    setWindowTitle("Mask editor");
    setModal(false);
    setWindowFlags(windowFlags()
        | Qt::WindowMaximizeButtonHint
        | Qt::WindowMinimizeButtonHint);
    resize(900, 700);
    buildUi();
}

void MaskEditorDialog::buildUi()
{
    m_canvas = new MaskCanvas(this);
    m_scroll = new QScrollArea(this);
    m_scroll->setWidget(m_canvas);
    m_scroll->setWidgetResizable(false);
    m_scroll->setAlignment(Qt::AlignCenter);
    m_scroll->setBackgroundRole(QPalette::Dark);
    m_canvas->setScrollArea(m_scroll);

    // ---- spin + slider ----
    m_innerSpin = new QSpinBox(this);
    m_innerSpin->setRange(0, 512);
    m_innerSpin->setValue(50);
    m_innerSpin->setFixedWidth(70);
    m_innerSlider = new QSlider(Qt::Horizontal, this);
    m_innerSlider->setRange(0, 512);
    m_innerSlider->setValue(50);

    m_outerSpin = new QSpinBox(this);
    m_outerSpin->setRange(1, 512);
    m_outerSpin->setValue(100);
    m_outerSpin->setFixedWidth(70);
    m_outerSlider = new QSlider(Qt::Horizontal, this);
    m_outerSlider->setRange(1, 512);
    m_outerSlider->setValue(100);

    auto *radiiBox = new QGroupBox("Brush radius", this);
    auto *radiiForm = new QFormLayout(radiiBox);
    radiiForm->addRow("Inner:", m_innerSpin);
    radiiForm->addRow("Inner slider:", m_innerSlider);
    radiiForm->addRow("Outer:", m_outerSpin);
    radiiForm->addRow("Outer slider:", m_outerSlider);

    // ---- size slider: scales both radii proportionally ----
    m_sizeSlider = new QSlider(Qt::Horizontal, this);
    m_sizeSlider->setRange(1, 200);   // percent
    m_sizeSlider->setValue(100);

    auto *sizeBox = new QGroupBox("Quick size", this);
    auto *sizeLayout = new QVBoxLayout(sizeBox);
    sizeLayout->addWidget(m_sizeSlider);

	// --- brush/eraser radiobuttons ---
//	auto *colorBox = new QGroupBox("Brush color", this);
//	auto *colorLayout = new QVBoxLayout(colorBox);
    m_brushRadio = new QRadioButton("Brush", this);
    m_eraserRadio = new QRadioButton("Eraser", this);
    m_brushRadio->setChecked(true);
	auto *modeGroup = new QButtonGroup(this);
	modeGroup->addButton(m_brushRadio);
	modeGroup->addButton(m_eraserRadio);

	// --- two independent gray sliders ---
	m_brushGraySlider = new QSlider(Qt::Horizontal, this);
	m_brushGraySlider->setRange(0, 255);
	m_brushGraySlider->setValue(255);

	m_eraserGraySlider = new QSlider(Qt::Horizontal, this);
	m_eraserGraySlider->setRange(0, 255);
	m_eraserGraySlider->setValue(0);

	auto *brushGrayRow = new QHBoxLayout();
	brushGrayRow->addWidget(new QLabel("Brush gray:", this));
	brushGrayRow->addWidget(m_brushGraySlider, 1);

	auto *eraserGrayRow = new QHBoxLayout();
	eraserGrayRow->addWidget(new QLabel("Eraser gray:", this));
	eraserGrayRow->addWidget(m_eraserGraySlider, 1);

	auto *brushBox = new QGroupBox("Brush mode", this);
	auto *brushLayout = new QVBoxLayout(brushBox);
	brushLayout->addWidget(m_brushRadio);
	brushLayout->addLayout(brushGrayRow);
	brushLayout->addWidget(m_eraserRadio);
	brushLayout->addLayout(eraserGrayRow);

    // ---- fill buttons ----
    auto *clearBtn = new QPushButton("Clear (black)", this);
    auto *fillBtn  = new QPushButton("Fill with color", this);
    auto *fillRow = new QHBoxLayout();
    fillRow->addWidget(clearBtn);
    fillRow->addWidget(fillBtn);

    // ---- opacity ----
    m_opacitySlider = new QSlider(Qt::Horizontal, this);
    m_opacitySlider->setRange(0, 100);
    m_opacitySlider->setValue(50);
    m_opacityLabel = new QLabel("50%", this);
    m_opacityLabel->setMinimumWidth(40);
    auto *opacityRow = new QHBoxLayout();
    opacityRow->addWidget(new QLabel("Mask opacity:", this));
    opacityRow->addWidget(m_opacitySlider, 1);
    opacityRow->addWidget(m_opacityLabel);

    // ---- buttons ----
    m_saveBtn   = new QPushButton("Save...", this);
    m_okBtn     = new QPushButton("OK", this);
    m_cancelBtn = new QPushButton("Cancel", this);
    auto *btnRow = new QHBoxLayout();
    btnRow->addStretch(1);
    btnRow->addWidget(m_saveBtn);
    btnRow->addWidget(m_okBtn);
    btnRow->addWidget(m_cancelBtn);

	// ---- layout: left = canvas, right = controls ----
    auto *leftCol = new QVBoxLayout();
    leftCol->addWidget(m_scroll, 1);
    leftCol->addLayout(opacityRow);

    auto *rightCol = new QVBoxLayout();
    rightCol->addWidget(radiiBox);
    rightCol->addWidget(sizeBox);
	rightCol->addWidget(brushBox);
    rightCol->addLayout(fillRow);
    rightCol->addStretch(1);
    rightCol->addLayout(btnRow);

    auto *root = new QHBoxLayout(this);
    root->addLayout(leftCol, 3);
    root->addLayout(rightCol, 1);

	// --- connections ---
	connect(m_innerSpin, QOverload<int>::of(&QSpinBox::valueChanged),
		this, &MaskEditorDialog::onInnerChanged);
	connect(m_innerSlider, &QSlider::valueChanged,
		this, &MaskEditorDialog::onInnerChanged);
	connect(m_outerSpin, QOverload<int>::of(&QSpinBox::valueChanged),
		this, &MaskEditorDialog::onOuterChanged);
	connect(m_outerSlider, &QSlider::valueChanged,
		this, &MaskEditorDialog::onOuterChanged);
	connect(m_sizeSlider, &QSlider::valueChanged,
		this, &MaskEditorDialog::onSizeSliderChanged);

	connect(m_canvas, &MaskCanvas::brushRadiiChanged,
		this, &MaskEditorDialog::onRadiiFromCanvas);

	connect(m_brushRadio, &QRadioButton::toggled,
		this, [this](bool checked) { if (checked) applyEraserMode(false); });
	connect(m_eraserRadio, &QRadioButton::toggled,
		this, [this](bool checked) { if (checked) applyEraserMode(true); });

	connect(m_brushGraySlider, &QSlider::valueChanged,
		this, &MaskEditorDialog::onBrushGrayChanged);
	connect(m_eraserGraySlider, &QSlider::valueChanged,
		this, &MaskEditorDialog::onEraserGrayChanged);

	connect(m_opacitySlider, &QSlider::valueChanged,
		this, &MaskEditorDialog::onOpacityChanged);

	connect(clearBtn, &QPushButton::clicked,
		this, [this]() { m_canvas->clearMask(); });
	connect(fillBtn, &QPushButton::clicked,
		this, [this]() { m_canvas->fillMask(m_canvas->activeGray()); });
		

    // ---- color radios
    connect(m_brushRadio, &QRadioButton::toggled,
        this, [this](bool checked) {
        if (checked) { m_canvas->setEraser(false); }
    });
    connect(m_eraserRadio, &QRadioButton::toggled,
        this, [this](bool checked) {
        if (checked) { m_canvas->setEraser(true); }
    });

    // ---- buttons ----
    connect(m_saveBtn,   &QPushButton::clicked, this, &MaskEditorDialog::onSaveClicked);
    connect(m_okBtn,     &QPushButton::clicked, this, &MaskEditorDialog::onOkClicked);
    connect(m_cancelBtn, &QPushButton::clicked, this, &MaskEditorDialog::onCancelClicked);
}

void MaskEditorDialog::loadImages(const QImage &reference, const QImage &mask,
	const QString &suggestedPath)
{
	m_reference = reference;
	m_suggestedPath = suggestedPath;

	if (reference.isNull()) {
		m_mask = QImage();
	}
	else if (mask.isNull() || mask.size() != reference.size()) {
		m_mask = QImage(reference.size(), QImage::Format_Grayscale8);
		m_mask.fill(0);
	}
	else {
		m_mask = mask.convertToFormat(QImage::Format_Grayscale8);
	}

	m_canvas->setBaseImage(m_reference);
	m_canvas->setMaskImage(m_mask);
	m_canvas->setBrushGray(m_brushGraySlider->value());
	m_canvas->setEraserGray(m_eraserGraySlider->value());
	m_canvas->setBrushRadii(m_innerSpin->value(), m_outerSpin->value());
	applyEraserMode(m_eraserRadio->isChecked());
	setRadii(m_innerSpin->value(), m_outerSpin->value());
	m_canvas->setOpacity(m_opacitySlider->value() / 100.0);

	const int maxR = std::max(1, std::min(reference.width(), reference.height()) / 2);
	m_innerSpin->setMaximum(maxR);
	m_innerSlider->setMaximum(maxR);
	m_outerSpin->setMaximum(maxR);
	m_outerSlider->setMaximum(maxR);
	m_canvas->setBrushRadii(m_innerSpin->value(), m_outerSpin->value());
}

QImage MaskEditorDialog::mask() const
{
    return m_mask;
}

void MaskEditorDialog::onOkClicked()
{
	m_mask = m_canvas->maskImage();
	if (!m_mask.isNull())
		emit maskSaved(m_mask, QString());   // empty path = in-memory
	accept();
}

void MaskEditorDialog::onSaveClicked()
{
	m_mask = m_canvas->maskImage();
	if (m_mask.isNull()) {
		accept();
		return;
	}

	QString suggested = m_suggestedPath;
	if (suggested.isEmpty() && !m_reference.isNull()) {
		// cannot derive path without source file; leave empty
	}

	const QString path = QFileDialog::getSaveFileName(
		this, "Save mask", suggested, "PNG image (*.png)");
	if (path.isEmpty())
		return;

	if (!m_mask.save(path, "PNG")) {
		QMessageBox::warning(this, "Save error",
			"Could not save mask to:\n" + path);
		return;
	}
	emit maskSaved(m_mask, path);
	accept();
}

void MaskEditorDialog::onCancelClicked()
{
	reject();
}

void MaskEditorDialog::onOpacityChanged(int value)
{
	updateOpacityLabel();
	m_canvas->setOpacity(value / 100.0);
}

void MaskEditorDialog::updateOpacityLabel()
{
	m_opacityLabel->setText(QString("%1%").arg(m_opacitySlider->value()));
}

void MaskEditorDialog::setRadii(int inner, int outer)
{
	if (m_syncing) return;
	m_syncing = true;

	inner = std::max(0, inner);
	outer = std::max(inner + 1, outer);
	// clamp to the configured maximum (half of the smaller image side)
	const int maxR = m_innerSpin->maximum();
	inner = std::min(inner, maxR - 1);
	outer = std::min(outer, maxR);
	if (outer <= inner) outer = inner + 1;

	m_innerSpin->setValue(inner);
	m_innerSlider->setValue(inner);
	m_outerSpin->setValue(outer);
	m_outerSlider->setValue(outer);

	m_syncing = false;
	m_canvas->setBrushRadii(inner, outer);
}

void MaskEditorDialog::onInnerChanged(int value)
{
	if (m_syncing) return;
	int outer = m_outerSpin->value();
	if (value >= outer) outer = value + 1;
	setRadii(value, outer);
}

void MaskEditorDialog::onOuterChanged(int value)
{
	if (m_syncing) return;
	int inner = m_innerSpin->value();
	if (value <= inner) inner = std::max(0, value - 1);
	setRadii(inner, value);
}

void MaskEditorDialog::onSizeSliderChanged(int percent)
{
	if (m_syncing) return;
	const double f = std::max(0.05, percent / 100.0);   // never zero
	const int in = std::max(0, int(std::round(m_innerSpin->value() * f)));
	const int out = std::max(in + 1, int(std::round(m_outerSpin->value() * f)));
	setRadii(in, out);
}

void MaskEditorDialog::onRadiiFromCanvas(int inner, int outer)
{
	// canvas changed radii itself (wheel); sync widgets
	setRadii(inner, outer);
}

void MaskEditorDialog::applyEraserMode(bool eraser)
{
	m_canvas->setEraser(eraser);
	// enable only the slider that belongs to the active mode
	m_brushGraySlider->setEnabled(!eraser);
	m_eraserGraySlider->setEnabled(eraser);
}

void MaskEditorDialog::onBrushGrayChanged(int value)
{
	m_canvas->setBrushGray(value);
}

void MaskEditorDialog::onEraserGrayChanged(int value)
{
	m_canvas->setEraserGray(value);
}
