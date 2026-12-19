#pragma once

#include <QWidget>
#include <QJsonObject>

class QTreeWidget;
class QTreeWidgetItem;
class QPlainTextEdit;
class QToolBar;

class PromptPanel : public QWidget
{
    Q_OBJECT
public:
    explicit PromptPanel(const QString &title, QWidget *parent = nullptr);

    QString composeText() const;
    QString title() const { return m_title; }
	void setTreeFont(const QFont &font);
	void setEditFont(const QFont &font);

	QJsonObject toJson() const;
	void fromJson(const QJsonObject &obj);
public slots:
    void insertFromClipboard();
    void addNode();	// default: sibling after current / child of root if root selected
	void addChildNode();       // explicit: child at the beginning of current node's children
    void removeCurrentNode();
	void onViewTextChanged();
	void moveNodeUp();
	void moveNodeDown();
	void moveNodeRight();
	void moveNodeLeft();
signals:
    void textChanged();
	void nodeRenamed();          // emitted when a node's name changes via UI

private slots:
    void onTreeItemClicked(QTreeWidgetItem *item, int column);
    void onItemChanged(QTreeWidgetItem *item, int column);
    void refreshView();

private:
    QTreeWidgetItem *createLeaf(QTreeWidgetItem *parent,
                                const QString &name,
                                const QString &value,
								int index = -1);
	void finalizeNewNode(QTreeWidgetItem *newItem);
	bool isRoot(QTreeWidgetItem *item) const;
	void selectNode(QTreeWidgetItem *item);
	void refreshComposedView();
	void refreshEditableView();
	void updateToolbarState();
	QTreeWidgetItem *findInsertionTarget(QTreeWidgetItem *node) const;
	void updateMoveActions();
	void updateEnabledAppearance();
private:
	static QJsonObject nodeToJson(QTreeWidgetItem *item);
	static QTreeWidgetItem *nodeFromJson(QTreeWidgetItem *parent,
		const QJsonObject &obj);
	static QString ensureId(QTreeWidgetItem *item);

private:
    QString m_title;
    QTreeWidget *m_tree = nullptr;
    QPlainTextEdit *m_view = nullptr;
    QToolBar *m_toolbar = nullptr;
	QTreeWidgetItem *m_root = nullptr;
    QTreeWidgetItem *m_currentNode = nullptr;
	QAction *m_actPaste = nullptr;
	QAction *m_actAdd = nullptr;
	QAction *m_actAddCh = nullptr;
	QAction *m_actDel = nullptr;
	QAction *m_actMoveUp = nullptr;
	QAction *m_actMoveDown = nullptr;
	QAction *m_actMoveRight = nullptr;
	QAction *m_actMoveLeft = nullptr;
	bool m_updatingView = false;   // guard against feedback loops
	bool m_updatingTree = false;   // guards programmatic tree updates
};
