#pragma once

#include <QMainWindow>
#include <QTreeView>
#include <QGraphicsScene>
#include <QStandardItemModel>
#include <QToolBar>
#include <QActionGroup>
#include <QDockWidget>
#include <QStackedWidget>
#include <QTimer>
#include <memory>
#include <optional>
#include <vector>
#include <string>
#include <unordered_set>

#include "WelcomeWidget.h"
#include "ArchitectureModel.h"
#include "DbManager.h"
#include "DbManagerSQLite.h"
#include "DbManagerJson.h"
#include "GraphView.h"
#include "GraphModules/GraphEdgeItem.h"

class GraphNodeItem;
class QComboBox;

enum class ItemType : int
{
    Category = 0,
    Layer    = 1,
    Node     = 2
};

namespace NavRole
{
    constexpr int Id      = Qt::UserRole + 1;
    constexpr int Type    = Qt::UserRole + 2;
    constexpr int Subtype = Qt::UserRole + 3;
}

class ArchitectureFilterProxyModel;
class QLineEdit;
class QComboBox;
class QLabel;
class QMenu;
class QAction;
class ThemeEditorDock;
class ContainerScopeBar;
class ContainerBoundaryItem;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

    void setDb(const std::string& db_path);
    bool hasClipboard() const { return !clipboardNodes_.empty() || !cutNodeIds_.empty(); }
    void pasteNodesAt(const std::optional<QPointF>& targetPos = std::nullopt);
    void populateNavigator();
    GraphView* graphView() const { return graphView_; }
    QDockWidget* architectureDock() const { return architectureDock_; }
    ThemeEditorDock* themeDock() const { return themeDock_; }
    QMenu* themeMenu() const { return themeMenu_; }
    void populateThemeMenu();
    bool isRendering() const { return isRendering_; }
    ArchitectureModel* model() const { return model_; }
    void exportToInteractiveHtml(const QString& filePath = QString());

    enum class DbSaveState {
        NoDb,
        Saved,
        Saving,
        UnsavedChanges,
        Error
    };
    void setSaveStatus(DbSaveState state, const QString& details = QString());
    DbSaveState currentSaveState() const { return currentSaveState_; }
    bool hasUnsavedChanges() const { return hasUnsavedLayoutChanges_; }
    QAction* actionPreferences() const { return actionPreferences_; }
    QAction* actionConfigureShortcuts() const { return actionConfigureShortcuts_; }
    QAction* actionAutoSave() const { return actionAutoSave_; }
    QAction* actionApplicationFont() const { return actionApplicationFont_; }
    QLabel* saveStatusLabel() const { return saveStatusLabel_; }
    QMenu* viewMenu() const { return viewMenu_; }
    QMenu* helpMenu() const { return helpMenu_; }

protected:
    void closeEvent(QCloseEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

public slots:
    void cutSelectedNodes();
    void copySelectedNodes();
    void copySelectedNode();
    void pasteNodes();
    void setGlobalRoutingAlgorithm(EdgeRoutingAlgorithm algo);
    void showSelectedInGraph();
    void showNodeInGraph(NodeId nodeId);
    void showLayerInGraph(LayerId layerId);
    void focusIntoContainer(NodeId containerId);
    void stepUpContainerScope();
    void exitContainerScope();
    void applyContainerScope(std::optional<NodeId> containerId);
    void updateScopedBoundary(NodeId targetId);
    void focusSelectedContainer();
    void openContainerSizeDialog(NodeId containerId);
    void openActiveContainerSizeDialog();
    std::optional<NodeId> activeContainerScope() const { return activeContainerScope_; }
    ContainerScopeBar* containerScopeBar() const { return scopeBar_; }
    std::unordered_set<NodeId> collectScopedNodeIds(NodeId rootContainerId) const;
    GraphSnapshot extractScopedSnapshot(NodeId containerId) const;
    void refreshActiveGraph();
    void saveLayout();
    QGraphicsScene* scene() const { return scene_; }

private slots:
    void scheduleAutoSave();
    void openPreferencesDialog();
    void openFontChooserDialog();
    void onAutoSaveToggled(bool checked);
    void onAutoSaveConfigChanged(bool enabled);
    void onAutoSaveDelayChanged(int ms);
    void loadThemeFromFile();
    void saveTheme();
    void saveThemeAs();
    void switchThemePreset(const QString& path);
    void onTreeItemDoubleClicked(const QModelIndex& index);
    void onTreeItemClicked(const QModelIndex& index);
    void onSelectionChanged();
    void handleAddNodeAtPosition(QPointF pos);
    void handleConnectNodes(qulonglong srcId, qulonglong dstId);
    void deleteSelected();
    void connectSelectedNodes();
    void openShortcutConfigDialog();
    void updateShortcutLabels();
    void openConvertDialog();
    void exportCurrentAsJson();
    void exportCurrentAsSqlite();
    void reviewSelected();
    void approveSelected();
    void markSelectedChanged();
    void markSelectedInvalid();
    void verifyModelIntegrity();
    void onNavigatorContextMenu(const QPoint& pos);

private:
    void setupUi();
    void setupMenu();
    void setupRoutingMenuAndControls();
    void setupToolbar();
    void setupShortcuts();
    void setupConnections();
    void showWelcome();
    void showCanvas();
    void openDatabase();
    void createNewDatabase();
    void createNewNode();
    void createNewLayer();
    void renderGraph(const GraphSnapshot& snap);
    void setGraphMode(GraphView::Mode mode);

    enum class AlignType {
        Left,
        Right,
        CenterH,
        Top,
        Bottom,
        CenterV
    };
    void alignNodes(AlignType type);
    void alignHorizontal();
    void alignVertical();
    void distributeHorizontal();
    void distributeVertical();

    NodeId cloneNodeRecursive(NodeId sourceId,
                              std::optional<NodeId> newParentId,
                              qreal offsetX,
                              qreal offsetY);

    void updateNavStatus();

    QTreeView* navigator_{nullptr};
    QDockWidget* architectureDock_{nullptr};
    ThemeEditorDock* themeDock_{nullptr};
    QStandardItemModel* navModel_{nullptr};
    ArchitectureFilterProxyModel* navProxyModel_{nullptr};
    QLineEdit* treeSearchEdit_{nullptr};
    QComboBox* treeFilterCombo_{nullptr};
    QLabel* treeStatusLabel_{nullptr};

    QGraphicsScene* scene_{nullptr};
    GraphView* graphView_{nullptr};
    GraphNodeItem* primaryNode_{nullptr};
    bool isRendering_{false};

    QStackedWidget* centralStack_{nullptr};
    WelcomeWidget* welcomeWidget_{nullptr};

    QToolBar* graphToolBar_{nullptr};
    QToolBar* layoutToolBar_{nullptr};

    QAction* actionView_{nullptr};
    QAction* actionEdit_{nullptr};
    QAction* actionConnect_{nullptr};
    QAction* actionCut_{nullptr};
    QAction* actionCopy_{nullptr};
    QAction* actionPaste_{nullptr};
    QAction* actionDuplicate_{nullptr};
    QAction* actionAddNode_{nullptr};
    QAction* actionAddLayer_{nullptr};
    QAction* actionSaveLayout_{nullptr};
    QAction* actionExportCurrent_{nullptr};
    QAction* actionExportWhole_{nullptr};
    QAction* actionExportHtml_{nullptr};
    QAction* actionConvert_{nullptr};
    QAction* actionExportJson_{nullptr};
    QAction* actionExportSqlite_{nullptr};
    QAction* duplicateBtn_{nullptr};
    QMenu*   viewMenu_{nullptr};
    QMenu*   toolbarsMenu_{nullptr};
    QMenu*   themeMenu_{nullptr};
    QMenu*   appThemeMenu_{nullptr};
    QMenu*   helpMenu_{nullptr};
    void setupApplicationThemeMenu(QMenu* parentMenu);
    void loadCustomApplicationTheme();
    void openCustomApplicationThemesFolder();
    void showAboutDialog();
    void showShortcutsReferenceDialog();
    QAction* actionConfigureShortcuts_{nullptr};
    QAction* actionOpenTheme_{nullptr};
    QAction* actionSaveTheme_{nullptr};
    QAction* actionSaveThemeAs_{nullptr};
    QAction* actionResetTheme_{nullptr};
    QAction* presetSeparator_{nullptr};
    QList<QAction*> presetActions_;
    QActionGroup* presetActionGroup_{nullptr};
    QMenu*   governanceMenu_{nullptr};
    QAction* actionReview_{nullptr};
    QAction* actionApprove_{nullptr};
    QAction* actionMarkChanged_{nullptr};
    QAction* actionMarkInvalid_{nullptr};
    QAction* actionVerifyIntegrity_{nullptr};
    QAction* actionShowBadges_{nullptr};

    QMenu*   routingMenu_{nullptr};
    QActionGroup* routingActionGroup_{nullptr};
    QAction* actionLineJumps_{nullptr};

    std::string currentDbPath_;

    QAction* actionAlignLeft_{nullptr};
    QAction* actionAlignCenterH_{nullptr};
    QAction* actionAlignRight_{nullptr};
    QAction* actionAlignTop_{nullptr};
    QAction* actionAlignCenterV_{nullptr};
    QAction* actionAlignBottom_{nullptr};
    QAction* actionDistH_{nullptr};
    QAction* actionDistV_{nullptr};

    // --- Clipboard Data ---
    struct ClipboardNode {
        NodeData data;
        QPointF localPos;
        bool isRoot{false};
        std::vector<LayerId> layers;
    };
    std::vector<ClipboardNode> clipboardNodes_;
    int pasteOffsetMultiplier_{1};

    // --- Cut Buffer Data ---
    struct CutNodeRecord {
        NodeId id;
        QPointF originalScenePos;
        bool isRoot{false};
    };
    std::vector<CutNodeRecord> cutNodeIds_;

    QTimer* autoSaveTimer_{nullptr};
    std::unique_ptr<DbManager> db_{nullptr};
    ArchitectureModel* model_{nullptr};

    void setupSaveStatusWidget();
    bool maybePromptSaveUnsavedChanges();

    bool hasUnsavedLayoutChanges_{false};
    QAction* actionPreferences_{nullptr};
    QAction* actionAutoSave_{nullptr};
    QAction* actionApplicationFont_{nullptr};
    QWidget* saveStatusContainer_{nullptr};
    QLabel* saveStatusIndicator_{nullptr};
    QLabel* saveStatusLabel_{nullptr};
    DbSaveState currentSaveState_{DbSaveState::NoDb};

    QWidget* canvasContainer_{nullptr};
    ContainerScopeBar* scopeBar_{nullptr};
    ContainerBoundaryItem* boundaryItem_{nullptr};
    std::optional<NodeId> activeContainerScope_{std::nullopt};
    std::vector<NodeId> containerBreadcrumbTrail_;
    bool showExternalLinks_{true};
    QAction* actionFocusContainer_{nullptr};
    QAction* actionExitContainerScope_{nullptr};
};