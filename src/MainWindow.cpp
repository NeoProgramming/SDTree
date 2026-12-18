#include "mainwindow.h"
#include "generateworker.h"

#include <QTreeWidget>
#include <QPlainTextEdit>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QSplitter>
#include <QInputDialog>
#include <QMessageBox>
#include <QLabel>
#include <QUuid>
#include <QGroupBox>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QLineEdit>
#include <QFileDialog>
#include <QMenu>
#include <QMenuBar>
#include <QProcess>
#include <QComboBox>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonValue>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QUrl>
#include <QAction>
#include <QFileDialog>
#include <QMessageBox>
#include <QFile>
#include <QJsonDocument>
#include <QJsonArray>
#include <QCloseEvent>
#include <QCheckBox>
#include <climits>

#include "PromptPanel.h"
#include "maskededitordialog.h"

static const char kProjectFilter[] = "SD Tree project (*.sdtree);;JSON (*.json)";

MainWindow::MainWindow(QWidget *parent)
	: QMainWindow(parent)
{
	// регистрация типа для передачи
	qRegisterMetaType<GenerationTask>("GenerationTask");

	m_settings.loadSettings();
	loadProfiles();	

	setupCentralLayout();
	createMenus();
	createProjectMenu();
	
	setWindowTitle("SD GUI");
	resize(1100, 700);

	initWidgetsFromDefaults();
	
	populateProfileCombo();

	setAcceptDrops(true);

	// initial project
	if (!m_settings.lastProjectPath.isEmpty()
		&& QFile::exists(m_settings.lastProjectPath)) {
		loadProject(m_settings.lastProjectPath);
	}
	updateProjectActions();


	connect(m_posPanel, &PromptPanel::textChanged,
		this, &MainWindow::markProjectModified);
	connect(m_negPanel, &PromptPanel::textChanged,
		this, &MainWindow::markProjectModified);

	connect(m_posPanel, &PromptPanel::nodeRenamed,
		this, &MainWindow::markProjectModified);
	connect(m_negPanel, &PromptPanel::nodeRenamed,
		this, &MainWindow::markProjectModified);

	// ---- воркер в отдельном потоке ----
	m_worker = new GenerateWorker({ m_settings.serverBase, m_settings.outPath }); // без parent, переедет в поток
	m_worker->moveToThread(&m_workerThread);
		
	
	connect(&m_workerThread, &QThread::finished,
		m_worker, &QObject::deleteLater);

	connect(this, &MainWindow::enqueueTask,
		m_worker, &GenerateWorker::enqueueTask);
		
	connect(m_worker, &GenerateWorker::taskStarted, this,
		[this](const QString &id, int cur, int total) {
		// обновить строку статуса задачи в m_queueView
	});

	// Приём сигналов Worker
	connect(m_worker, &GenerateWorker::imageSaved, this,
		[this](const QString &id, const QString &path, qint64 seed) {
		m_queueView->addItem(QString(" ok %1  (seed: %2)").arg(path).arg(seed));
		// здесь же можно записать .sdp: path без .N.png + ".sdp"
	});

	connect(m_worker, &GenerateWorker::taskFinished, this,
		[this](const QString &id, bool ok, const QString &err) {
		// пометить задачу как завершённую/ошибочную
		m_generateBtn->setEnabled(true);
	});

	connect(m_worker, &GenerateWorker::queueEmpty, 
		this, &MainWindow::onQueueEmpty);
	
	m_workerThread.start();

	connect(m_generateBtn, &QPushButton::clicked,
		this, &MainWindow::onGenerateClicked);
}

MainWindow::~MainWindow()
{
	m_workerThread.quit();
	m_workerThread.wait();
}

void MainWindow::readParamsInto(GenerationParams &p) const
{
	p.repeatCount = m_repeatSpin->value();
	p.baseSeed = m_baseSeedSpin->value();
	p.seedDelta = m_deltaSpin->value();
	p.width = m_widthSpin->value();
	p.height = m_heightSpin->value();
	p.steps = m_stepsSpin->value();
	p.cfgScale = m_cfgSpin->value();

	p.comment = m_commentEdit->text().trimmed();
	p.filePrefix = m_prefixEdit->text().trimmed();
	p.outputFormat = m_formatCombo->currentText();
	p.outputQuality = m_qualitySpin->value();
	p.saveSdp = m_saveSdpCheck->isChecked();
	p.saveMetadata = m_saveMetaCheck->isChecked();

	p.initImagePath = m_initEdit->text().trimmed();
	if (!m_maskImage.isNull()) {
		p.maskImagePath = QString();          // not a file path
		p.maskInMemory = m_maskImage;
	}
	else if (!m_maskPath.isEmpty()) {
		p.maskImagePath = m_maskPath;
		p.maskInMemory = QImage();
	}
	else {
		p.maskImagePath = QString();
		p.maskInMemory = QImage();
	}
	p.strength = m_strengthSpin->value();
}

QGroupBox *MainWindow::buildOutputGroup()
{
	auto *outBox = new QGroupBox("Output", this);
	auto *outForm = new QFormLayout(outBox);

	m_commentEdit = new QLineEdit(outBox);
	m_commentEdit->setPlaceholderText("(optional description)");
	outForm->addRow("Comment:", m_commentEdit);

	m_prefixEdit = new QLineEdit(outBox);
	m_prefixEdit->setPlaceholderText("(optional file prefix)");
	outForm->addRow("File prefix:", m_prefixEdit);

	m_formatCombo = new QComboBox(outBox);
	m_formatCombo->addItems({ "png", "jpg" });
	outForm->addRow("Format:", m_formatCombo);

	m_qualitySpin = new QSpinBox(outBox);
	m_qualitySpin->setRange(1, 100);
	m_qualitySpin->setValue(90);
	m_qualitySpin->setEnabled(false);
	outForm->addRow("JPG quality:", m_qualitySpin);

	m_saveSdpCheck = new QCheckBox("Save .sdp", outBox);
	m_saveSdpCheck->setChecked(true);
	outForm->addRow(m_saveSdpCheck);

	m_saveMetaCheck = new QCheckBox("Save to metadata", outBox);
	m_saveMetaCheck->setChecked(true);
	outForm->addRow(m_saveMetaCheck);

	connect(m_formatCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
		this, [this](int) {
		m_qualitySpin->setEnabled(m_formatCombo->currentText() == "jpg");
	});

	return outBox;
}

QGroupBox *MainWindow::buildParamsGroup()
{
	auto *box = new QGroupBox("Generation parameters", this);
	auto *grid = new QGridLayout(box);

	// --- repeatCount ---
	grid->addWidget(new QLabel("Repeats:"), 0, 0);
	m_repeatSpin = new QSpinBox(box);
	m_repeatSpin->setRange(1, 999);
	m_repeatSpin->setToolTip("How many images should be generated with this prompt?");
	m_repeatSpin->setFixedWidth(50);
	grid->addWidget(m_repeatSpin, 0, 1);

	// --- baseSeed ---
	grid->addWidget(new QLabel("Seed (-1 = random):"), 1, 0);
	m_baseSeedSpin = new QSpinBox(box);
	m_baseSeedSpin->setRange(-1, INT_MAX);
	m_baseSeedSpin->setToolTip("-1: random seed for each image");
	m_baseSeedSpin->setFixedWidth(50);
	grid->addWidget(m_baseSeedSpin, 1, 1);

	// --- seedDelta ---
	grid->addWidget(new QLabel("Seed step:"), 2, 0);
	m_deltaSpin = new QSpinBox(box);
	m_deltaSpin->setRange(-1000000, 1000000);
	m_deltaSpin->setToolTip("0: same seed; 1: +1 for each image");
	m_deltaSpin->setFixedWidth(50);
	grid->addWidget(m_deltaSpin, 2, 1);

	// --- width / height ---
	grid->addWidget(new QLabel("Width:"), 3, 0);
	m_widthSpin = new QSpinBox(box);
	m_widthSpin->setRange(64, 4096);
	m_widthSpin->setSingleStep(8);
	m_widthSpin->setFixedWidth(50);
	grid->addWidget(m_widthSpin, 3, 1);

	grid->addWidget(new QLabel("Height:"), 4, 0);
	m_heightSpin = new QSpinBox(box);
	m_heightSpin->setRange(64, 4096);
	m_heightSpin->setSingleStep(8);
	m_heightSpin->setFixedWidth(50);
	grid->addWidget(m_heightSpin, 4, 1);

	// --- steps ---
	grid->addWidget(new QLabel("Steps:"), 5, 0);
	m_stepsSpin = new QSpinBox(box);
	m_stepsSpin->setRange(1, 150);
	m_stepsSpin->setFixedWidth(50);
	grid->addWidget(m_stepsSpin, 5, 1);

	// --- cfgScale ---
	grid->addWidget(new QLabel("CFG scale:"), 6, 0);
	m_cfgSpin = new QDoubleSpinBox(box);
	m_cfgSpin->setRange(1.0, 30.0);
	m_cfgSpin->setDecimals(1);
	m_cfgSpin->setSingleStep(0.5);
	m_cfgSpin->setFixedWidth(50);
	grid->addWidget(m_cfgSpin, 6, 1);

	grid->setColumnStretch(1, 1);
	return box;
}

QGroupBox *MainWindow::buildImg2ImgGroup()
{
	auto *box = new QGroupBox("Image to image (optional)", this);
	auto *grid = new QGridLayout(box);

	// --- init image ---
	grid->addWidget(new QLabel("Init image:"), 0, 0);
	m_initEdit = new QLineEdit(box);
	m_initEdit->setPlaceholderText("(empty = txt2img)");
	m_initEdit->setToolTip("Reference image for img2img. Leave empty to use txt2img.");
	grid->addWidget(m_initEdit, 0, 1);

	m_initBrowseBtn = new QPushButton("...", box);
	m_initBrowseBtn->setFixedWidth(30);
	grid->addWidget(m_initBrowseBtn, 0, 2);

	// --- mask image ---
	grid->addWidget(new QLabel("Mask:"), 1, 0);
	m_maskEdit = new QLineEdit(box);
	m_maskEdit->setPlaceholderText("(optional, img2img only)");
	m_maskEdit->setToolTip("Optional mask for img2img. White areas are regenerated.");
	grid->addWidget(m_maskEdit, 1, 1);

	m_maskBrowseBtn = new QPushButton("...", box);
	m_maskBrowseBtn->setFixedWidth(30);
	grid->addWidget(m_maskBrowseBtn, 1, 2);

	// после m_maskBrowseBtn:
	m_editMaskBtn = new QPushButton("Edit", box);
	m_editMaskBtn->setFixedWidth(45);
	grid->addWidget(m_editMaskBtn, 1, 3);

	// --- strength ---
	grid->addWidget(new QLabel("Strength:"), 2, 0);
	m_strengthSpin = new QDoubleSpinBox(box);
	m_strengthSpin->setRange(0.0, 1.0);
	m_strengthSpin->setSingleStep(0.05);
	m_strengthSpin->setDecimals(2);
	m_strengthSpin->setToolTip("denoising_strength for img2img");
	grid->addWidget(m_strengthSpin, 2, 1, 1, 2);

	grid->setColumnStretch(1, 1);

	// --- browse handlers ---
	connect(m_initBrowseBtn, &QPushButton::clicked, this, [this]() {
		const QString f = QFileDialog::getOpenFileName(
			this, "Select init image", QString(),
			"Images (*.png *.jpg *.jpeg *.bmp *.webp)");
		if (!f.isEmpty())
			m_initEdit->setText(f);
	});

	connect(m_maskBrowseBtn, &QPushButton::clicked, this, [this]() {
		const QString path = QFileDialog::getOpenFileName(
			this, "Select mask", QString(), "PNG image (*.png)");
		if (path.isEmpty()) return;
		QImage m(path);
		if (m.isNull()) { /* warn */ return; }
		m_maskImage = m.convertToFormat(QImage::Format_Grayscale8);
		m_maskPath = path;
		updateMaskField();
	});


	connect(m_editMaskBtn, &QPushButton::clicked,
		this, &MainWindow::openMaskEditor);

	// --- mask edit enabled only when init set ---
	auto updateMaskEnabled = [this]() {
		const bool hasInit = !m_initEdit->text().trimmed().isEmpty();
		m_maskEdit->setEnabled(hasInit);
		m_maskBrowseBtn->setEnabled(hasInit);
		m_strengthSpin->setEnabled(hasInit);
		m_editMaskBtn->setEnabled(hasInit);
	};
	connect(m_initEdit, &QLineEdit::textChanged, this, updateMaskEnabled);
	updateMaskEnabled();

	return box;
}

void MainWindow::updateMaskField()
{
	if (!m_maskImage.isNull()) {
		m_maskEdit->setText("<in memory>");
	}
	else if (!m_maskPath.isEmpty()) {
		m_maskEdit->setText(m_maskPath);
	}
	else {
		m_maskEdit->clear();
	}
}

bool MainWindow::fileReadable(const QString &path) const
{
	QFileInfo fi(path);
	return fi.exists() && fi.isFile() && fi.isReadable();
}

bool MainWindow::validateParams(const GenerationParams &p, QString *errorOut) const
{
	if (p.width % 8 != 0 || p.height % 8 != 0) {
		*errorOut = "Width and height must be multiples of 8.";
		return false;
	}
	if (p.width < 64 || p.height < 64) {
		*errorOut = "Width and height must be at least 64.";
		return false;
	}
	if (p.baseSeed < -1) {
		*errorOut = "Base seed must be -1 (random) or >= 0.";
		return false;
	}
	if (p.repeatCount < 1) {
		*errorOut = "Repeat count must be >= 1.";
		return false;
	}

	const bool hasInit = !p.initImagePath.isEmpty();
	const bool hasMask = !p.maskImagePath.isEmpty();

	if (hasInit && !fileReadable(p.initImagePath)) {
		*errorOut = QString("Init image is not readable: %1").arg(p.initImagePath);
		return false;
	}
	if (hasMask && !hasInit) {
		*errorOut = "Mask requires an init image (img2img mode).";
		return false;
	}
	if (hasMask && !fileReadable(p.maskImagePath)) {
		*errorOut = QString("Mask image is not readable: %1").arg(p.maskImagePath);
		return false;
	}
	if (p.strength < 0.0 || p.strength > 1.0) {
		*errorOut = "Strength must be in [0, 1].";
		return false;
	}
	return true;
}

void MainWindow::onGenerateClicked()
{
	GenerationTask task;
	
	task.posPrompt = m_posPanel->composeText().trimmed();
	if (task.posPrompt.trimmed().isEmpty()) {
		QMessageBox::warning(this, "Empty prompt",
			"Include at least one segment containing text.");
		return;
	}
	task.negPrompt = m_negPanel->composeText().trimmed();
	
	readParamsInto(task.params);   // снимок с виджетов — в задачу

	QString err;
	if (!validateParams(task.params, &err)) {
		QMessageBox::warning(this, "Invalid parameters", err);
		return;
	}
	
	task.taskId = QUuid::createUuid().toString(QUuid::WithoutBraces);	
	
	m_queueView->addItem(QString("Time [%1] %2  (repeat=%3, seed=%4, delta=%5)")
		.arg(task.taskId.left(8))
		.arg(task.posPrompt.left(60))
		.arg(task.params.repeatCount)
		.arg(task.params.baseSeed)
		.arg(task.params.seedDelta));

	emit enqueueTask(task);
}

void MainWindow::onQueueEmpty()
{
	m_generateBtn->setEnabled(true);


	m_queueView->addItem("generation finished");
//	if (success) {
//		m_queueView->addItem("Saved: " + filePath);
//	}
//	else {
//		m_queueView->addItem("Error: " + error);
//		QMessageBox::warning(this, "Generation error", error);
//	}
}

void MainWindow::initWidgetsFromDefaults()
{
	m_repeatSpin->setValue(m_settings.repeatCount);
	m_baseSeedSpin->setValue(static_cast<int>(m_settings.baseSeed));
	m_deltaSpin->setValue(static_cast<int>(m_settings.seedDelta));
	m_widthSpin->setValue(m_settings.width);
	m_heightSpin->setValue(m_settings.height);
	m_stepsSpin->setValue(m_settings.steps);
	m_cfgSpin->setValue(m_settings.cfgScale);

	m_formatCombo->setCurrentText(m_settings.outFormat);
	m_qualitySpin->setValue(m_settings.outQuality);
	m_saveSdpCheck->setChecked(m_settings.saveMdp);
	m_saveMetaCheck->setChecked(m_settings.saveMetadata);
	m_prefixEdit->setText(m_settings.filePrefix);

	m_initEdit->setText(m_settings.initImagePath);
	m_maskEdit->setText(m_settings.maskImagePath);
	m_strengthSpin->setValue(m_settings.strength);
}

void MainWindow::collectDefaultsFromWidgets()
{
	m_settings.repeatCount = m_repeatSpin->value();
	m_settings.baseSeed = m_baseSeedSpin->value();
	m_settings.seedDelta = m_deltaSpin->value();
	m_settings.width = m_widthSpin->value();
	m_settings.height = m_heightSpin->value();
	m_settings.steps = m_stepsSpin->value();
	m_settings.cfgScale = m_cfgSpin->value();

	m_settings.outFormat = m_formatCombo->currentText();
	m_settings.outQuality = m_qualitySpin->value();
	m_settings.saveMdp = m_saveSdpCheck->isChecked();
	m_settings.saveMetadata = m_saveMetaCheck->isChecked();
	m_settings.filePrefix = m_prefixEdit->text();
}

void MainWindow::closeEvent(QCloseEvent *e)
{
	if (m_projectModified) {
		const auto btn = QMessageBox::question(
			this, "Unsaved changes",
			"Project has unsaved changes. Save before closing?",
			QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
		if (btn == QMessageBox::Cancel) {
			e->ignore();
			return;
		}
		if (btn == QMessageBox::Save) {
			if (!saveProject()) {
				e->ignore();
				return;
			}
		}
	}

	m_workerThread.quit();
	m_workerThread.wait();

	// копируем значения виджетов обратно в cfg (воркер уже не работает
	// по задачам, но чтобы не было гонки — делаем после остановки потока)

	collectDefaultsFromWidgets();
	m_settings.saveSettings();

	QMainWindow::closeEvent(e);
}

void MainWindow::setupCentralLayout()
{
	// --- left column: two PromptPanels stacked (positive on top, negative below) ---
	m_posPanel = new PromptPanel("Positive prompt", this);
	m_negPanel = new PromptPanel("Negative prompt", this);

	auto *leftSplitter = new QSplitter(Qt::Vertical, this);
	leftSplitter->addWidget(m_posPanel);
	leftSplitter->addWidget(m_negPanel);
	leftSplitter->setStretchFactor(0, 2);   // positive: 2/3 height
	leftSplitter->setStretchFactor(1, 1);   // negative: 1/3 height
	leftSplitter->setSizes({ 400, 200 });

	// --- right column: settings + buttons + queue/log ---
	auto *rightWidget = new QWidget(this);
	auto *rightLayout = new QVBoxLayout(rightWidget);

	// models
	m_profileCombo = new QComboBox(this);
	rightLayout->addWidget(new QLabel("Server profile:", rightWidget));
	rightLayout->addWidget(m_profileCombo);

	rightLayout->addWidget(buildOutputGroup());
	rightLayout->addWidget(buildParamsGroup());
	rightLayout->addWidget(buildImg2ImgGroup());

	m_generateBtn = new QPushButton("Generate", rightWidget);
	m_stopBtn = new QPushButton("Stop", rightWidget);
	m_abortBtn = new QPushButton("Abort", rightWidget);
	auto *btnRow = new QHBoxLayout();
	btnRow->addWidget(m_generateBtn);
	btnRow->addWidget(m_stopBtn);
	btnRow->addWidget(m_abortBtn);
	rightLayout->addLayout(btnRow);

	rightLayout->addWidget(new QLabel("Queue / Log", rightWidget));
	m_queueView = new QListWidget(rightWidget);
	rightLayout->addWidget(m_queueView, 1);              // take remaining space

	// --- main horizontal splitter: left ~2/3, right ~1/3 ---
	auto *mainSplitter = new QSplitter(Qt::Horizontal, this);
	mainSplitter->addWidget(leftSplitter);
	mainSplitter->addWidget(rightWidget);
	mainSplitter->setStretchFactor(0, 2);   // left 2/3 width
	mainSplitter->setStretchFactor(1, 1);   // right 1/3 width
	mainSplitter->setSizes({ 700, 350 });

	setCentralWidget(mainSplitter);

	if (!m_settings.treeFontName.isEmpty() && m_settings.treeFontSize > 0) {
		m_fontTree = QFont(m_settings.treeFontName, m_settings.treeFontSize);
		m_posPanel->setTreeFont(m_fontTree);
		m_negPanel->setTreeFont(m_fontTree);
	}
	if (!m_settings.editFontName.isEmpty() && m_settings.editFontSize > 0) {
		m_fontEdit = QFont(m_settings.editFontName, m_settings.editFontSize);
		m_posPanel->setEditFont(m_fontEdit);
		m_negPanel->setEditFont(m_fontEdit);
	}
}

void MainWindow::openMaskEditor()
{
	const QString initPath = m_initEdit->text().trimmed();
	if (initPath.isEmpty()) return;

	QImage base(initPath);
	if (base.isNull()) { /* warn */ return; }

	QImage mask = m_maskImage;
	if (mask.isNull() && !m_maskPath.isEmpty())
		mask.load(m_maskPath);
	if (!mask.isNull() && mask.size() != base.size())
		mask = QImage();

	// suggested path: <init_dir>/<init_basename>.mask.png
	const QFileInfo fi(initPath);
	const QString suggested = fi.dir().filePath(
		fi.completeBaseName() + ".mask.png");

	if (!m_maskDialog) {
		m_maskDialog = new MaskEditorDialog(this);
		connect(m_maskDialog, &MaskEditorDialog::maskSaved,
			this, [this](const QImage &m, const QString &path) {
			m_maskImage = m;
			m_maskPath = path;   // empty = in-memory
			updateMaskField();
		});
	}
	m_maskDialog->loadImages(base, mask, suggested);
	m_maskDialog->show();
	m_maskDialog->raise();
	m_maskDialog->activateWindow();
	/*
	const QString refPath = m_initEdit->text().trimmed();
	if (refPath.isEmpty()) {
		QMessageBox::warning(this, "No reference image",
			"Set init image before editing mask.");
		return;
	}

	QImage ref(refPath);
	if (ref.isNull()) {
		QMessageBox::warning(this, "Cannot load image",
			QString("Failed to load: %1").arg(refPath));
		return;
	}

	QImage existingMask;
	const QString maskPath = m_maskEdit->text().trimmed();
	if (!maskPath.isEmpty())
		existingMask = QImage(maskPath);

	if (!m_maskDialog) {
		m_maskDialog = new MaskEditorDialog(this);
		connect(m_maskDialog, &MaskEditorDialog::maskSaved,
			this, [this](const QImage &mask) {
			const QString path = QFileDialog::getSaveFileName(
				this, "Save mask", QString(),
				"PNG image (*.png)");
			if (path.isEmpty())
				return;
			if (!mask.save(path, "PNG")) {
				QMessageBox::warning(this, "Save failed",
					QString("Cannot save mask to: %1").arg(path));
				return;
			}
			m_maskEdit->setText(path);
		});
	}

	m_maskDialog->loadImages(ref, existingMask);
	m_maskDialog->show();
	m_maskDialog->raise();
	m_maskDialog->activateWindow();*/
}

// mainwindow.cpp
void MainWindow::createMenus()
{
	QMenu *serverMenu = menuBar()->addMenu("Server");

	m_launchAct = new QAction("Launch", this);
	m_stopAct = new QAction("Stop", this);
	m_stopAct->setEnabled(false);

	connect(m_launchAct, &QAction::triggered, this, &MainWindow::launchServer);
	connect(m_stopAct, &QAction::triggered, this, &MainWindow::stopServer);

	serverMenu->addAction(m_launchAct);
	serverMenu->addAction(m_stopAct);
}

void MainWindow::updateServerActions()
{
	// Если процесс есть и он НЕ остановлен (Running или Starting)
	bool isActive = (m_serverProcess != nullptr) &&
		(m_serverProcess->state() != QProcess::NotRunning);

	if (m_launchAct) m_launchAct->setEnabled(!isActive);
	if (m_stopAct)   m_stopAct->setEnabled(isActive);
	if (m_profileCombo) m_profileCombo->setEnabled(!isActive);
}

void MainWindow::launchServer()
{
	if (m_serverProcess) return;   // уже запущен
	if (m_profileCombo->currentIndex() < 0) return;

	const LaunchProfile &p = currentProfile();

	m_serverProcess = new QProcess(this);

	// Собираем полную команду для сервера в одну строку
	// Важно: пути с пробелами нужно взять в кавычки
	QString fullCommand = QString("%1").arg(p.program);
	for (const QString &arg : p.arguments) {
		fullCommand += " " + arg;
	}

	// Запускаем через cmd: start открывает новое окно, /k оставляет его после завершения
	m_serverProcess->setProgram("cmd.exe");
	m_serverProcess->setArguments({
		"/c", "start",
		"SD Server Console", // Заголовок окна
		"cmd", "/k", fullCommand
		});


//	m_serverProcess->setProgram(p.program);
//	m_serverProcess->setArguments(p.arguments);
	// перенаправляем вывод в лог (если есть QPlainTextEdit для лога)
//	m_serverProcess->setProcessChannelMode(QProcess::MergedChannels);

	// В launchServer() после создания m_serverProcess:
	connect(m_serverProcess, &QProcess::started, this, [this]() {
		// Процесс реально запустился
		updateServerActions();
	});
	connect(m_serverProcess, &QProcess::stateChanged, this, [this](QProcess::ProcessState state) {
		// Обновляем при любом изменении состояния
		updateServerActions();
	});
	connect(m_serverProcess, &QProcess::readyRead, this, [this]() {
		const QByteArray data = m_serverProcess->readAll();
		// m_logView->appendPlainText(QString::fromLocal8Bit(data));
	});

	connect(m_serverProcess, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
		this, [this](int, QProcess::ExitStatus) {
		m_serverProcess->deleteLater();
		m_serverProcess = nullptr;
		updateServerActions();
	});

	connect(m_serverProcess, &QProcess::errorOccurred,
		this, [this](QProcess::ProcessError) {
		// показать ошибку
	});

	m_serverProcess->start();
}

void MainWindow::stopServer()
{
	if (!m_serverProcess) return;

	m_serverProcess->terminate();
	if (!m_serverProcess->waitForFinished(3000)) {
		m_serverProcess->kill();
		m_serverProcess->waitForFinished(1000);
	}
}

// получение выбранного профиля
const LaunchProfile &MainWindow::currentProfile() const
{
	return m_profiles.at(m_profileCombo->currentIndex());
}

// mainwindow.cpp
void MainWindow::loadProfiles()
{
	QFile file("profiles.json");
	if (!file.open(QIODevice::ReadOnly)) 
		return;

	QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
	if (!doc.isArray()) 
		return;

	m_profiles.clear();
	for (const QJsonValue &v : doc.array()) {
		if (!v.isObject()) 
			continue;
		QJsonObject obj = v.toObject();
		LaunchProfile p;
		p.name = obj["name"].toString();
		p.program = obj["program"].toString();
		if (p.program.isEmpty())
			p.program = m_settings.serverPath;
		for (const QJsonValue &a : obj["arguments"].toArray())
			p.arguments << a.toString();
		m_profiles.append(p);
	}
}

void MainWindow::populateProfileCombo()
{
	m_profileCombo->clear();
	for (const auto &p : m_profiles)
		m_profileCombo->addItem(p.name);
}

void MainWindow::openImageForEditing(const QString &path)
{
	QFileInfo fi(path);
	if (!fi.exists() || !fi.isFile()) {
		QMessageBox::warning(this, "Open image",
			"File not found:\n" + path);
		return;
	}
	m_initEdit->setText(fi.absoluteFilePath());
	// опционально: сразу открыть редактор маски
	// m_maskEditBtn->click();
}

void MainWindow::dragEnterEvent(QDragEnterEvent *e)
{
	if (e->mimeData()->hasUrls()) {
		const QList<QUrl> urls = e->mimeData()->urls();
		if (!urls.isEmpty()) {
			const QString path = urls.first().toLocalFile();
			const QString suffix = QFileInfo(path).suffix().toLower();
			static const QStringList allowed = {
				"png", "jpg", "jpeg", "bmp", "webp"
			};
			if (allowed.contains(suffix)) {
				e->acceptProposedAction();
				return;
			}
		}
	}
	e->ignore();
}

void MainWindow::dropEvent(QDropEvent *e)
{
	if (!e->mimeData()->hasUrls())
		return;
	const QList<QUrl> urls = e->mimeData()->urls();
	if (urls.isEmpty())
		return;

	const QString path = urls.first().toLocalFile();
	if (path.isEmpty())
		return;

	m_initEdit->setText(path);
	e->acceptProposedAction();
}

void MainWindow::createProjectMenu()
{
	QMenu *projectMenu = menuBar()->addMenu("Project");

	QAction *newAct = projectMenu->addAction("New");
	connect(newAct, &QAction::triggered, this, &MainWindow::newProject);

	QAction *openAct = projectMenu->addAction("Open...");
	connect(openAct, &QAction::triggered, this, &MainWindow::openProject);

	m_saveAct = projectMenu->addAction("Save");
	connect(m_saveAct, &QAction::triggered, this, [this]() { saveProject(); });

	m_saveAsAct = projectMenu->addAction("Save As...");
	connect(m_saveAsAct, &QAction::triggered, this, [this]() { saveProjectAs(); });

	projectMenu->addSeparator();

	QAction *quitAct = projectMenu->addAction("Quit");
	connect(quitAct, &QAction::triggered, this, &QWidget::close);
}

QJsonObject MainWindow::projectToJson() const
{
	QJsonObject root;
	root["version"] = 1;
	root["positive"] = m_posPanel->toJson();
	root["negative"] = m_negPanel->toJson();
	return root;
}

void MainWindow::projectFromJson(const QJsonObject &root)
{
	const int version = root.value("version").toInt(1);
	if (version != 1) {
		QMessageBox::warning(this, "Project",
			QString("Unknown project version: %1").arg(version));
		return;
	}
	
	const QSignalBlocker b1(m_posPanel);
	const QSignalBlocker b2(m_negPanel);

	m_posPanel->fromJson(root.value("positive").toObject());
	m_negPanel->fromJson(root.value("negative").toObject());
	m_projectModified = false;
}

void MainWindow::markProjectModified()
{
	if (!m_projectModified) {
		m_projectModified = true;
		updateProjectActions();
	}
}

void MainWindow::updateProjectActions()
{
	if (m_saveAct)
		m_saveAct->setEnabled(m_projectModified);
	setWindowModified(m_projectModified);
	QString title = "SD GUI";
	if (!m_currentProjectPath.isEmpty())
		title = QFileInfo(m_currentProjectPath).fileName() + " - " + title;
	setWindowTitle(title + (m_projectModified ? " [*]" : ""));
}

void MainWindow::newProject()
{
	if (m_projectModified) {
		const auto btn = QMessageBox::question(
			this, "Unsaved changes",
			"Discard unsaved changes?",
			QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
		if (btn == QMessageBox::Cancel) return;
		if (btn == QMessageBox::Save && !saveProject()) return;
	}
	m_posPanel->fromJson(QJsonObject());   // resets to empty root
	m_negPanel->fromJson(QJsonObject());
	m_currentProjectPath.clear();
	m_projectModified = false;
	m_settings.lastProjectPath.clear();
	m_settings.saveSettings();
	updateProjectActions();
}

void MainWindow::openProject()
{
	if (m_projectModified) {
		const auto btn = QMessageBox::question(
			this, "Unsaved changes",
			"Save current project before opening another?",
			QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
		if (btn == QMessageBox::Cancel) return;
		if (btn == QMessageBox::Save && !saveProject()) return;
	}
	const QString path = QFileDialog::getOpenFileName(
		this, "Open project", QString(), kProjectFilter);
	if (path.isEmpty()) return;
	loadProject(path);
}

bool MainWindow::saveProject()
{
	if (m_currentProjectPath.isEmpty())
		return saveProjectAs();
	QFile f(m_currentProjectPath);
	if (!f.open(QIODevice::WriteOnly)) {
		QMessageBox::warning(this, "Save error",
			"Cannot write file:\n" + m_currentProjectPath);
		return false;
	}
	f.write(QJsonDocument(projectToJson()).toJson(QJsonDocument::Indented));
	f.close();

	m_projectModified = false;
	m_settings.lastProjectPath = m_currentProjectPath;
	m_settings.saveSettings();
	updateProjectActions();
	return true;
}

bool MainWindow::saveProjectAs()
{
	QString path = QFileDialog::getSaveFileName(
		this, "Save project", m_currentProjectPath, kProjectFilter);
	if (path.isEmpty()) return false;
	if (!path.endsWith(".sdtree", Qt::CaseInsensitive) &&
		!path.endsWith(".json", Qt::CaseInsensitive)) {
		path += ".sdtree";
	}
	m_currentProjectPath = path;
	return saveProject();
}

void MainWindow::loadProject(const QString &path)
{
	QFile f(path);
	if (!f.open(QIODevice::ReadOnly)) {
		QMessageBox::warning(this, "Open error",
			"Cannot read file:\n" + path);
		return;
	}
	QJsonParseError err;
	const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &err);
	f.close();
	if (err.error != QJsonParseError::NoError || !doc.isObject()) {
		QMessageBox::warning(this, "Open error",
			"Invalid project JSON: " + err.errorString());
		return;
	}

	projectFromJson(doc.object());
	m_currentProjectPath = path;
	m_settings.lastProjectPath = path;
	m_settings.saveSettings();
	updateProjectActions();
}
