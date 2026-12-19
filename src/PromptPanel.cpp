#include "promptpanel.h"

#include <QTreeWidget>
#include <QPlainTextEdit>
#include <QToolBar>
#include <QToolButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QSplitter>
#include <QClipboard>
#include <QGuiApplication>
#include <QSignalBlocker>
#include <QMessageBox>
#include <QJsonArray>
#include <QUuid>
#include <QDebug>
#include <functional>

PromptPanel::PromptPanel(const QString &title, QWidget *parent)
    : QWidget(parent)
    , m_title(title)
{
	// --- toolbar ---
	m_toolbar = new QToolBar(this);
	m_toolbar->setIconSize(QSize(20, 20));
	//m_toolbar->setToolButtonStyle(Qt::ToolButtonTextOnly);
	m_toolbar->setToolButtonStyle(Qt::ToolButtonIconOnly);


	m_actPaste = m_toolbar->addAction(QIcon(":/icons/res/paste.png"), "Paste text");
	m_actPaste->setToolTip("Insert clipboard text into the current node");
	connect(m_actPaste, &QAction::triggered, this, &PromptPanel::insertFromClipboard);

	m_actAdd = m_toolbar->addAction(QIcon(":/icons/res/ins-next.png"), "Add node");
	connect(m_actAdd, &QAction::triggered, this, &PromptPanel::addNode);

	m_actAddCh = m_toolbar->addAction(QIcon(":/icons/res/ins-child.png"), "Add child node");
	connect(m_actAddCh, &QAction::triggered, this, &PromptPanel::addChildNode);

	m_actDel = m_toolbar->addAction(QIcon(":/icons/res/remove.png"), "Remove node");
	connect(m_actDel, &QAction::triggered, this, &PromptPanel::removeCurrentNode);

	m_actMoveUp = m_toolbar->addAction(QIcon(":/icons/res/move-up.png"), "Up");
	connect(m_actMoveUp, &QAction::triggered, this, &PromptPanel::moveNodeUp);

	m_actMoveDown = m_toolbar->addAction(QIcon(":/icons/res/move-down.png"), "Down");
	connect(m_actMoveDown, &QAction::triggered, this, &PromptPanel::moveNodeDown);

	m_actMoveLeft = m_toolbar->addAction(QIcon(":/icons/res/move-left.png"), "Left");
	connect(m_actMoveLeft, &QAction::triggered, this, &PromptPanel::moveNodeLeft);

	m_actMoveRight = m_toolbar->addAction(QIcon(":/icons/res/move-right.png"), "Right");
	connect(m_actMoveRight, &QAction::triggered, this, &PromptPanel::moveNodeRight);

	

	// --- tree ---
	m_tree = new QTreeWidget(this);
	m_tree->setHeaderLabel(title);
	m_tree->setColumnCount(1);
	m_tree->setHeaderHidden(true);
	m_tree->setRootIsDecorated(false);
	connect(m_tree, &QTreeWidget::itemClicked,
		this, &PromptPanel::onTreeItemClicked);
	connect(m_tree, &QTreeWidget::itemChanged,
		this, &PromptPanel::onItemChanged);

	connect(m_tree, &QTreeWidget::itemChanged,
		this, [](QTreeWidgetItem *it, int col) {
		qDebug() << "itemChanged" << (it ? it->text(0) : "null") << col;
	});

	// --- view ---
	m_view = new QPlainTextEdit(this);
	m_view->setPlaceholderText("Composed prompt appears here (root selected)");
	connect(m_view, &QPlainTextEdit::textChanged,
		this, &PromptPanel::onViewTextChanged);

	// --- layout: tree left, view right ---
	auto *leftWidget = new QWidget(this);
	auto *leftLayout = new QVBoxLayout(leftWidget);
	leftLayout->setContentsMargins(0, 0, 0, 0);
	leftLayout->addWidget(m_toolbar);
	leftLayout->addWidget(m_tree, 1);

	auto *splitter = new QSplitter(Qt::Horizontal, this);
	splitter->addWidget(leftWidget);
	splitter->addWidget(m_view);
	splitter->setStretchFactor(0, 1);
	splitter->setStretchFactor(1, 2);

	auto *rootLayout = new QVBoxLayout(this);
	rootLayout->setContentsMargins(0, 0, 0, 0);
	rootLayout->addWidget(splitter);

	// --- initial content: root + one leaf ---
	m_root = new QTreeWidgetItem(m_tree, { title });
	m_root->setFlags((m_root->flags() & ~Qt::ItemIsEditable) | Qt::ItemIsUserCheckable);
	m_root->setCheckState(0, Qt::Checked);
	m_root->setData(0, Qt::UserRole, "root");

	QTreeWidgetItem *firstLeaf = createLeaf(m_root, "text", "");
	m_root->setExpanded(true);

	m_currentNode = firstLeaf;
	m_tree->setCurrentItem(firstLeaf);
	selectNode(firstLeaf);

	auto style = QStringLiteral(R"(
    QToolButton {
        background: #e4e0d8;
        border-top: 2px solid #ffffff;
        border-left: 2px solid #ffffff;
        border-bottom: 2px solid #404040;
        border-right: 2px solid #404040;
        padding: 1px;
        margin: 0px;
    }
    QToolButton:hover { 
        background: #d0dce4; 
    }
    QToolButton:pressed {
        border-top: 2px solid #404040;
        border-left: 2px solid #404040;
        border-bottom: 2px solid #ffffff;
        border-right: 2px solid #ffffff;
        padding-top: 3px; padding-left: 3px;
        padding-bottom: 1px; padding-right: 1px;
    }
	)");
	m_toolbar->setStyleSheet(style);

}

QTreeWidgetItem *PromptPanel::createLeaf(QTreeWidgetItem *parent,
                                         const QString &name,
                                         const QString &value,
										 int index /* = -1 */)
{
	auto *item = new QTreeWidgetItem();
	item->setText(0, name);
	item->setFlags(item->flags() | Qt::ItemIsUserCheckable | Qt::ItemIsEditable);
	item->setCheckState(0, Qt::Checked);
	item->setData(0, Qt::UserRole, name);
	item->setData(0, Qt::UserRole + 1, value);
	item->setData(0, Qt::UserRole + 2,
		QUuid::createUuid().toString(QUuid::WithoutBraces));

	if (index < 0 || index >= parent->childCount())
		parent->addChild(item);
	else
		parent->insertChild(index, item);

	return item;
}

QTreeWidgetItem *PromptPanel::findInsertionTarget(QTreeWidgetItem *node) const
{
    if (!node)
        return nullptr;
    // if node has text -> insert directly
    if (node->data(0, Qt::UserRole + 1).isValid())
        return node;
    // else first child with text, or first child at all
    for (int i = 0; i < node->childCount(); ++i) {
        if (node->child(i)->data(0, Qt::UserRole + 1).isValid())
            return node->child(i);
    }
    return node->childCount() > 0 ? node->child(0) : nullptr;
}

bool PromptPanel::isRoot(QTreeWidgetItem *item) const
{
	return item == m_root;
}

void PromptPanel::onTreeItemClicked(QTreeWidgetItem *item, int)
{
	if (!item)
		return;
	m_currentNode = item;
	selectNode(item);
}

void PromptPanel::onItemChanged(QTreeWidgetItem *item, int column)
{
	if (column != 0)
		return;
	if (m_updatingTree)
		return;
	
	updateEnabledAppearance();

	// checkbox or label change -> if root is currently shown, refresh composition
	if (isRoot(m_currentNode)) {
		refreshComposedView();		
		emit textChanged();
	}
	else { //if (item == m_currentNode) {
		// name of current leaf changed; nothing to do for view text
		// --- rename detection ---
		// The displayed text is item->text(0). For leaves, UserRole stores the
		// canonical name used by the project format. If they differ, the user
		// renamed the node.
		const QVariant storedName = item->data(0, Qt::UserRole);
		if (storedName.isValid() && storedName.toString() != item->text(0)) {
			item->setData(0, Qt::UserRole, item->text(0));
			emit nodeRenamed();
			return;
		}
	}
}

void PromptPanel::onViewTextChanged()
{
	if (m_updatingView)
		return;
	if (!m_currentNode || isRoot(m_currentNode))
		return;
	// write edit back into the node
	m_currentNode->setData(0, Qt::UserRole + 1, m_view->toPlainText());
	emit textChanged();
}

void PromptPanel::refreshView()
{
    m_view->setPlainText(composeText());
    emit textChanged();
}

QString PromptPanel::composeText() const
{
    QStringList parts;
    std::function<void(QTreeWidgetItem *)> walk = [&](QTreeWidgetItem *item) {
        if (item->checkState(0) != Qt::Checked)
            return;
        const QVariant text = item->data(0, Qt::UserRole + 1);
        if (text.isValid()) {
            const QString s = text.toString().trimmed();
            if (!s.isEmpty())
                parts << s;
        }
        for (int i = 0; i < item->childCount(); ++i)
            walk(item->child(i));
    };
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i)
        walk(m_tree->topLevelItem(i));
    return parts.join(", ");
}

void PromptPanel::selectNode(QTreeWidgetItem *item)
{
	if (!item)
		return;

	if (isRoot(item)) {
		// root: composed, read-only, no editing controls
		m_view->setReadOnly(true);
		m_view->setPlaceholderText("Composed prompt (read-only)");
		refreshComposedView();
	}
	else {
		// leaf: edit the node text directly
		m_view->setReadOnly(false);
		m_view->setPlaceholderText("Node text");
		refreshEditableView();
	}
	updateToolbarState();
}

void PromptPanel::refreshComposedView()
{
	m_updatingView = true;
	{
		QSignalBlocker blocker(m_view);
		m_view->setPlainText(composeText());
	}
	m_updatingView = false;
}

void PromptPanel::refreshEditableView()
{
	if (!m_currentNode)
		return;
	m_updatingView = true;
	{
		QSignalBlocker blocker(m_view);
		m_view->setPlainText(
			m_currentNode->data(0, Qt::UserRole + 1).toString());
	}
	m_updatingView = false;
}

void PromptPanel::updateToolbarState()
{
	const bool rootSelected = isRoot(m_currentNode);
	m_actPaste->setEnabled(!rootSelected);
	m_actAdd->setEnabled(true);                 // add works for both root and leaves
	m_actDel->setEnabled(!rootSelected && m_currentNode->parent() != nullptr);
	updateMoveActions();
}

void PromptPanel::insertFromClipboard()
{
	if (!m_currentNode || isRoot(m_currentNode))
		return;

	const QString clip = QGuiApplication::clipboard()->text().trimmed();
	if (clip.isEmpty())
		return;

	const QString old = m_currentNode->data(0, Qt::UserRole + 1).toString();
	const QString updated = old.isEmpty() ? clip : (old + ", " + clip);

	m_currentNode->setData(0, Qt::UserRole + 1, updated);
	m_tree->setCurrentItem(m_currentNode);
	refreshEditableView();
	emit textChanged();
}

void PromptPanel::addNode()
{
	if (!m_currentNode)
		return;

	QTreeWidgetItem *newItem = nullptr;

	if (isRoot(m_currentNode)) {
		newItem = createLeaf(m_root, "text", "", 0);      // beginning of root's children
	}
	else {
		QTreeWidgetItem *parent = m_currentNode->parent();
		if (!parent)
			parent = m_root;
		const int idx = parent->indexOfChild(m_currentNode) + 1;  // right after current
		newItem = createLeaf(parent, "text", "", idx);
		parent->setExpanded(true);
	}

	finalizeNewNode(newItem);
}

void PromptPanel::addChildNode()
{
	if (!m_currentNode)
		return;

	QTreeWidgetItem *newItem = createLeaf(m_currentNode, "text", "", 0);  // first child
	m_currentNode->setExpanded(true);

	finalizeNewNode(newItem);
}

void PromptPanel::finalizeNewNode(QTreeWidgetItem *newItem)
{
	if (!newItem)
		return;

	m_tree->setCurrentItem(newItem);
	m_currentNode = newItem;
	selectNode(newItem);
	emit textChanged();

	m_tree->scrollToItem(newItem);
	m_tree->setFocus(Qt::OtherFocusReason);
	m_tree->editItem(newItem, 0);
}

void PromptPanel::removeCurrentNode()
{
	if (!m_currentNode || isRoot(m_currentNode))
		return;
	QTreeWidgetItem *parent = m_currentNode->parent();
	if (!parent)
		return;
	QMessageBox::StandardButton reply = QMessageBox::question(
		this,
		tr("Confirm Delete"),
		tr("Are you sure you want to delete node?"),
		QMessageBox::Yes | QMessageBox::No,
		QMessageBox::No
	);
	if (reply != QMessageBox::Yes)
		return;

	delete m_currentNode;
	m_currentNode = parent;
	m_tree->setCurrentItem(parent);
	selectNode(parent);
	emit textChanged();
}

void PromptPanel::setTreeFont(const QFont &font)
{
	m_tree->setFont(font);
}

void PromptPanel::setEditFont(const QFont &font)
{
	m_view->setFont(font);
}

QJsonObject PromptPanel::nodeToJson(QTreeWidgetItem *item)
{
	QJsonObject obj;
	obj["id"] = item->data(0, Qt::UserRole + 2).toString();
	obj["name"] = item->text(0);

	const QVariant text = item->data(0, Qt::UserRole + 1);
	if (text.isValid())
		obj["text"] = text.toString();

	obj["checked"] = (item->checkState(0) == Qt::Checked);
	obj["expanded"] = item->isExpanded();

	QJsonArray children;
	for (int i = 0; i < item->childCount(); ++i)
		children.append(nodeToJson(item->child(i)));
	obj["children"] = children;

	return obj;
}

QJsonObject PromptPanel::toJson() const
{
	// The panel root is not serialized as a regular node; we serialize
	// its children array so that loading can rebuild the root itself.
	QJsonObject root;
	root["name"] = m_root->text(0);
	root["checked"] = (m_root->checkState(0) == Qt::Checked);

	QJsonArray children;
	for (int i = 0; i < m_root->childCount(); ++i)
		children.append(nodeToJson(m_root->child(i)));
	root["children"] = children;

	return root;
}

QTreeWidgetItem *PromptPanel::nodeFromJson(QTreeWidgetItem *parent,
	const QJsonObject &obj)
{
	auto *item = new QTreeWidgetItem(parent);
	item->setText(0, obj["name"].toString());
	item->setFlags(item->flags() | Qt::ItemIsUserCheckable | Qt::ItemIsEditable);

	const bool hasText = obj.contains("text");
	if (hasText)
		item->setData(0, Qt::UserRole + 1, obj["text"].toString());

	// meta: name is stored in UserRole so addNode/insert logic keeps working
	item->setData(0, Qt::UserRole, obj["name"].toString());
	item->setData(0, Qt::UserRole + 2, obj["id"].toString());

	item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
	item->setCheckState(0, obj["checked"].toBool(true)
		? Qt::Checked : Qt::Unchecked);

	const QJsonArray children = obj["children"].toArray();
	for (const QJsonValue &v : children) {
		if (v.isObject())
			nodeFromJson(item, v.toObject());
	}

	item->setExpanded(obj["expanded"].toBool(false));
	return item;
}

void PromptPanel::fromJson(const QJsonObject &obj)
{
	m_updatingTree = true;

	// wipe current tree (but keep the QTreeWidget object)
	while (m_root->childCount() > 0)
		delete m_root->takeChild(0);

	m_root->setText(0, obj.value("name").toString(m_title));
	m_root->setCheckState(0, obj.value("checked").toBool(true)
		? Qt::Checked : Qt::Unchecked);

	const QJsonArray children = obj["children"].toArray();
	for (const QJsonValue &v : children) {
		if (v.isObject())
			nodeFromJson(m_root, v.toObject());
	}

	m_root->setExpanded(true);

	// update current node & view
	if (m_root->childCount() > 0) {
		m_currentNode = m_root->child(0);
		m_tree->setCurrentItem(m_currentNode);
		selectNode(m_currentNode);
	}
	else {
		m_currentNode = m_root;
		m_tree->setCurrentItem(m_root);
		selectNode(m_root);
	}
	m_updatingTree = false;
	updateEnabledAppearance();
	emit textChanged();
}

void PromptPanel::moveNodeUp()
{
	if (!m_currentNode || isRoot(m_currentNode))
		return;
	QTreeWidgetItem *parent = m_currentNode->parent();
	if (!parent)
		return;
	const int idx = parent->indexOfChild(m_currentNode);
	if (idx <= 0)
		return;

	// take and reinsert one position earlier
	QTreeWidgetItem *item = parent->takeChild(idx);
	parent->insertChild(idx - 1, item);
	m_tree->setCurrentItem(item);
	selectNode(item);
	emit textChanged();
	updateMoveActions();
}

void PromptPanel::moveNodeDown()
{
	if (!m_currentNode || isRoot(m_currentNode))
		return;
	QTreeWidgetItem *parent = m_currentNode->parent();
	if (!parent)
		return;
	const int idx = parent->indexOfChild(m_currentNode);
	if (idx < 0 || idx >= parent->childCount() - 1)
		return;

	QTreeWidgetItem *item = parent->takeChild(idx);
	parent->insertChild(idx + 1, item);
	m_tree->setCurrentItem(item);
	selectNode(item);
	emit textChanged();
	updateMoveActions();
}

void PromptPanel::moveNodeRight()
{
	if (!m_currentNode || isRoot(m_currentNode))
		return;
	QTreeWidgetItem *parent = m_currentNode->parent();
	if (!parent)
		return;
	const int idx = parent->indexOfChild(m_currentNode);
	if (idx <= 0)
		return;   // no previous sibling

	QTreeWidgetItem *prev = parent->child(idx - 1);
	QTreeWidgetItem *item = parent->takeChild(idx);
	prev->addChild(item);
	prev->setExpanded(true);

	m_tree->setCurrentItem(item);
	selectNode(item);
	emit textChanged();
	updateMoveActions();
}

void PromptPanel::moveNodeLeft()
{
	if (!m_currentNode || isRoot(m_currentNode))
		return;
	QTreeWidgetItem *parent = m_currentNode->parent();
	if (!parent || isRoot(parent))
		return;   // parent is the root: cannot move further out

	QTreeWidgetItem *grand = parent->parent();
	if (!grand)
		return;
	const int parentIdx = grand->indexOfChild(parent);
	QTreeWidgetItem *item = parent->takeChild(
		parent->indexOfChild(m_currentNode));
	grand->insertChild(parentIdx + 1, item);

	m_tree->setCurrentItem(item);
	selectNode(item);
	emit textChanged();
	updateMoveActions();
}

void PromptPanel::updateMoveActions()
{
	const bool isLeaf = m_currentNode && !isRoot(m_currentNode);
	QTreeWidgetItem *parent = isLeaf ? m_currentNode->parent() : nullptr;

	bool canUp = false, canDown = false, canRight = false, canLeft = false;
	if (isLeaf && parent) {
		const int idx = parent->indexOfChild(m_currentNode);
		canUp = idx > 0;
		canDown = idx < parent->childCount() - 1;
		canRight = idx > 0;
		canLeft = parent != m_root;
	}

	m_actMoveUp->setEnabled(canUp);
	m_actMoveDown->setEnabled(canDown);
	m_actMoveRight->setEnabled(canRight);
	m_actMoveLeft->setEnabled(canLeft);
}

void PromptPanel::updateEnabledAppearance()
{
	std::function<void(QTreeWidgetItem*, bool)> walk =
		[&](QTreeWidgetItem *item, bool ancestorChecked) {
		const bool effective = ancestorChecked
			&& item->checkState(0) == Qt::Checked;
		item->setForeground(0, effective ? QBrush(Qt::black)
			: QBrush(Qt::darkGray));
		for (int i = 0; i < item->childCount(); ++i)
			walk(item->child(i), effective);
	};
	for (int i = 0; i < m_root->childCount(); ++i)
		walk(m_root->child(i), true);
}
