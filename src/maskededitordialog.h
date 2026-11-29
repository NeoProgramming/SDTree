#pragma once

#include <QDialog>
#include <QImage>

class MaskCanvas;
class QSpinBox;
class QSlider;
class QRadioButton;
class QLabel;
class QScrollArea;
class QPushButton;

class MaskEditorDialog : public QDialog
{
    Q_OBJECT
public:
    explicit MaskEditorDialog(QWidget *parent = nullptr);

    void loadImages(const QImage &reference, const QImage &mask = QImage(),
                    const QString &suggestedPath = QString());

    QImage  mask() const;
    bool    hasMask() const { return !m_mask.isNull(); }
    QString suggestedMaskPath() const { return m_suggestedPath; }

signals:
    // Emitted when user clicks Save or OK. Contains the current mask.
    void maskSaved(const QImage &mask, const QString &savedPath);

private slots:
    void onSaveClicked();
    void onOkClicked();
    void onCancelClicked();
	void onInnerChanged(int value);
	void onOuterChanged(int value);
	void onSizeSliderChanged(int percent);
	void onBrushGrayChanged(int value);
	void onEraserGrayChanged(int value);
	void onOpacityChanged(int value);
	void onRadiiFromCanvas(int inner, int outer);

private:
    void buildUi();
    void updateOpacityLabel();
	void setRadii(int inner, int outer);   // sync all four widgets + canvas
	void applyEraserMode(bool eraser);

    MaskCanvas   *m_canvas = nullptr;
    QScrollArea  *m_scroll = nullptr;

    QSpinBox     *m_innerSpin = nullptr;
    QSpinBox     *m_outerSpin = nullptr;
    QSlider      *m_innerSlider = nullptr;
    QSlider      *m_outerSlider = nullptr;
    QSlider      *m_sizeSlider = nullptr;       // scales both

    QRadioButton *m_brushRadio = nullptr;
    QRadioButton *m_eraserRadio = nullptr;
	QSlider		 *m_brushGraySlider = nullptr;
	QSlider		 *m_eraserGraySlider = nullptr;

    QSlider      *m_opacitySlider = nullptr;
    QLabel       *m_opacityLabel = nullptr;

    QPushButton  *m_saveBtn = nullptr;
    QPushButton  *m_okBtn = nullptr;
    QPushButton  *m_cancelBtn = nullptr;

    QImage   m_reference;
    QImage   m_mask;
    QString  m_suggestedPath;
    bool     m_syncing = false;   // guard against feedback loops
};
