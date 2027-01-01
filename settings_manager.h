#ifndef SETTINGS_MANAGER_H
#define SETTINGS_MANAGER_H

#include <QObject>
#include <QSettings>
#include "autoreplace.h"
#include "text_scheme.h"
#include <QColor>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QPointF>
#include <QMap>

#include "cyberiada_constants.h"

class SettingsManager : public QObject {
    Q_OBJECT

public:
    static SettingsManager& instance();
    // copy every preference of legacy into an empty current store (EDIT-UI-5)
    static bool adoptSettings(QSettings& legacy, QSettings& current);
    // adopt the store of the pre-release application name of this vendor once
    static bool adoptLegacySettings(const QString& legacyApplication);
    // the user data folder of the plugins and the elements: <CYBERIADA_PRO_DATA_HOME>/
    // <organization>/<application> as XDG_DATA_HOME lays it out, else the system's
    static QString userDataFolder();

    void load();
    void loadDefaults();
    void save();

    bool getShowGrid() const { return showGrid; }
    void setShowGrid(bool value);
    double getGridSpacing() const { return gridSpacing; }
    void setGridSpacing(double value);

    // the structure tree and the properties docks (EDIT-UI-6)
    bool getShowStructureTree() const { return showStructureTree; }
    void setShowStructureTree(bool value);
    bool getShowProperties() const { return showProperties; }
    void setShowProperties(bool value);
    bool getShowChanges() const { return showChanges; }
    void setShowChanges(bool value);
    // the outline dock of a Markdown tab, shown by default (EDIT-MD-13)
    bool getShowOutline() const { return showOutline; }
    void setShowOutline(bool value);
    // the events and the methods of a diagram tab (EDIT-PROJ-16)
    bool getShowInterface() const { return showInterface; }
    void setShowInterface(bool value);

    bool getShowTransitionText() const { return showTransitionText; }
    void setShowTransitionText(bool value);
    // an FA tab draws a state's entry action as its output symbol alone (EDIT-MODE-8)
    bool getShowFASymbols() const { return showFASymbols; }
    void setShowFASymbols(bool value);

    // record the session (gestures and model actions) to a replayable script
    bool getLoggingEnabled() const { return loggingEnabled; }
    void setLoggingEnabled(bool value);

    // the auxiliary objects explaining the structure: the region borders and
    // the coordinate origins of the scene, the states and the regions
    bool getShowServiceObjects() const { return showServiceObjects; }
    void setShowServiceObjects(bool value);
    // the batch mode draws them without touching the stored preferences
    void overrideShowServiceObjects(bool value) { showServiceObjects = value; }

    // the CGML_COMPONENT formal comments are hidden on the scene by default
    // (EDIT-META-6); they stay in the element tree and the properties
    bool getShowComponentComments() const { return showComponentComments; }
    void setShowComponentComments(bool value);
    // the batch mode shows them without touching the stored preferences
    void overrideShowComponentComments(bool value) { showComponentComments = value; }

    // an architecture hides the unused board pins in place (docs/ARCH.md, Drawing)
    bool getCompactPins() const { return compactPins; }
    void setCompactPins(bool value);
    // a runtime override, like the service objects one: no signal, not persisted
    void overrideShowGrid(bool value) { showGrid = value; }
    // a runtime override of the element font, not persisted; it emits so the
    // text items re-apply their font (used to render an export in a chosen font)
    void overrideFontFamily(const QString& value);

    // runtime-only, never persisted: the batch mode hides all text elements
    // to keep the test output independent of the font metrics
    bool getShowText() const { return showText; }
    void setShowText(bool value) { showText = value; }

    bool getPrintMode() const { return printMode; }
    void setPrintMode(bool value);
    bool getSnapMode() const { return snapMode; }
    void setSnapMode(bool value);
    // the batch mode sets the snap state for the run only (EDIT-TOOL-14):
    // no signal, not persisted
    void overrideSnapMode(bool value) { snapMode = value; }
    void overrideGridSpacing(int value) { gridSpacing = value; }

    // the shared family of the element text, empty means the bundled font
    QString getFontFamily() const { return fontFamily; }
    void setFontFamily(const QString& value);
    // the point size of the text of the role; the formal comment follows the
    // comment size, so it has no setting of its own
    int getFontSize(FontRole role) const;
    void setFontSize(FontRole role, int value);
    // the font of the text editors apart from the diagram one (EDIT-MODE-27): an empty
    // family is the bundled one, the size in points
    QString getEditorFontFamily() const { return editorFontFamily; }
    void setEditorFontFamily(const QString& value);
    int getEditorFontSize() const { return editorFontSize; }
    void setEditorFontSize(int value);
    // the cursor of the text editors: a block over the character, else a line (EDIT-MODE-29)
    bool getEditorBlockCursor() const { return editorBlockCursor; }
    void setEditorBlockCursor(bool value);
    // the long lines of the text editors wrapped at the width, else scrolled (EDIT-MODE-30)
    bool getEditorWrap() const { return editorWrap; }
    void setEditorWrap(bool value);

    // the symbols of the quantities framed in the rendered Markdown and in its source (EDIT-DATA-2)
    bool getQuantitiesInView() const { return quantitiesInView; }
    void setQuantitiesInView(bool value);
    bool getQuantitiesInSource() const { return quantitiesInSource; }
    void setQuantitiesInSource(bool value);
    // the text width of the fill and fill as you type (EDIT-MD-22); the batch text-width
    // overrides the width for the run
    int  getTextWidth() const { return textWidth; }
    void setTextWidth(int value);
    void overrideTextWidth(int value);
    bool getFillAsYouType() const { return fillAsYouType; }
    void setFillAsYouType(bool value);
    // the indent of the source editors (EDIT-INDENT-7): the width, the form - tabs, else spaces -
    // and Indent automatically; the batch indent-width and indent-with override them for the run
    int  getIndentWidth() const { return indentWidth; }
    void setIndentWidth(int value);
    void overrideIndentWidth(int value);
    bool getIndentTabs() const { return indentTabs; }
    void setIndentTabs(bool value);
    void overrideIndentTabs(bool value);
    bool getAutoIndent() const { return autoIndent; }
    void setAutoIndent(bool value);

    // git (EDIT-GIT-1): the program, empty for the git of PATH, and Use git
    QString getGitProgram() const { return gitProgram; }
    void setGitProgram(const QString& value);
    bool getGitEnabled() const { return gitEnabled; }
    void setGitEnabled(bool value);
    // the Repository dock (EDIT-UI-6, EDIT-GIT-5): shown, its layout (0 tree, 1 groups),
    // Changed only and Untracked; Ignored is not stored
    // the folder the last project was made in (EDIT-PROJ-4)
    QString getProjectsFolder() const { return projectsFolder; }
    void setProjectsFolder(const QString& value);
    bool getShowProject() const { return showProject; }
    void setShowProject(bool value);
    bool getShowRepository() const { return showRepository; }
    void setShowRepository(bool value);
    // the Assistant dock, closed at first (EDIT-LLM-4)
    bool getShowAssistant() const { return showAssistant; }
    void setShowAssistant(bool value);
    // the dialogs of the assistant are written to files (EDIT-LLM-29); yes by default
    bool getKeepDialogs() const;
    void setKeepDialogs(bool value);
    // the folders with dialogs beside the documents, the last used one first
    QStringList getDialogFolders() const;
    void addDialogFolder(const QString& folder);
    // a random id, which tells the dialogs of this user from those of another
    QString getDialogOwner();
    int getRepositoryLayout() const { return repositoryLayout; }
    void setRepositoryLayout(int value);
    bool getRepositoryChangedOnly() const { return repositoryChangedOnly; }
    void setRepositoryChangedOnly(bool value);
    bool getRepositoryUntracked() const { return repositoryUntracked; }
    void setRepositoryUntracked(bool value);
    // the mode line under a source editor (EDIT-MODE-31)
    bool getShowModeLine() const { return showModeLine; }
    void setShowModeLine(bool value);

    // the reserved parts of an action are drawn bold: the entry/exit/do keyword
    // prefix, the internal transition event name, and the edge transition event
    // name (an event name is bold only when a guard or behaviour follows it)
    bool getBoldActionPrefix() const { return boldActionPrefix; }
    void setBoldActionPrefix(bool value);
    bool getBoldEventName() const { return boldEventName; }
    void setBoldEventName(bool value);
    bool getBoldTransitionEventName() const { return boldTransitionEventName; }
    void setBoldTransitionEventName(bool value);
    // the code parts of the texts are coloured by the platform language
    // (EDIT-TEXT-7); an export keeps the colours only when asked
    bool getHighlightCode() const { return highlightCode; }
    void setHighlightCode(bool value);
    bool getHighlightInExports() const { return highlightInExports; }
    void setHighlightInExports(bool value);
    // the Markdown comment bodies drawn rendered (EDIT-TEXT-14), off by default; the
    // command line and the batch verb set it for the run: signalled, not stored
    bool getRenderMarkdownComments() const { return renderMarkdownComments; }
    void setRenderMarkdownComments(bool value);
    void overrideRenderMarkdownComments(bool value);
    // a writable Markdown tab shows its rendered page beside the source (EDIT-MD-11)
    bool getMarkdownPreview() const { return markdownPreview; }
    void setMarkdownPreview(bool value);
    void overrideMarkdownPreview(bool value);

    // the interface language code (EDIT-UI-1): empty = the system one; read at
    // the start only, so a change applies at the next start
    QString getInterfaceLanguage() const { return interfaceLanguage; }
    void setInterfaceLanguage(const QString& value);

    QString getLastDirectory() const { return lastDirectory; }
    void setLastDirectory(const QString& value);
    // the most recently opened files, newest first (for the Open Recent menu)
    QStringList getRecentFiles() const { return recentFiles; }
    void addRecentFile(const QString& path);
    void clearRecentFiles();
    QSize getDialogSize() const { return dialogSize; }
    void setDialogSize(const QSize& value);
    // whether the extra options are shown in the file dialogs (collapsible)
    bool getOptionsExpanded() const { return optionsExpanded; }
    void setOptionsExpanded(bool value);
    // the last resolution chosen in the image export dialog (96 = 1:1)
    int getExportDpi() const { return exportDpi; }
    void setExportDpi(int value);
    // the last font family chosen in the image export dialog (empty = bundled)
    QString getExportFontFamily() const { return exportFontFamily; }
    void setExportFontFamily(const QString& value);
    // an SVG export records its source diagram in its metadata (EDIT-IO-8)
    bool getExportSvgMetadata() const { return exportSvgMetadata; }
    void setExportSvgMetadata(bool value);
    // the folder a diagram is copied into, relative to the Markdown text (EDIT-MD-5)
    QString getMarkdownDiagramFolder() const { return markdownDiagramFolder; }
    void setMarkdownDiagramFolder(const QString& value);
    // the folder an image is copied into, relative to the Markdown text (EDIT-MD-2)
    QString getMarkdownImageFolder() const { return markdownImageFolder; }
    void setMarkdownImageFolder(const QString& value);

    QColor getSelectionColor() const { return selectionColor; }
    void setSelectionColor(QColor value);
    int getSelectionBorderWidth() const { return selectionBorderWidth; }
    void setSelectionBorderWidth(int value);
    bool getSelectionInvertText() const { return selectionInvertText; }
    void setSelectionInvertText(bool value);

    // the plugin values and switches (docs/PLUGINS.md, Settings); read and
    // written through, the plugins come and go with the scans
    QString getPluginValue(const QString& plugin, const QString& parameter,
                           bool* found = nullptr) const;
    void setPluginValue(const QString& plugin, const QString& parameter, const QString& value);
    // a document value by the document key (pluginDocumentKey)
    QString getPluginDocumentValue(const QString& plugin, const QString& document,
                                   const QString& parameter, bool* found = nullptr) const;
    void setPluginDocumentValue(const QString& plugin, const QString& document,
                                const QString& parameter, const QString& value);
    bool getPluginEnabled(const QString& plugin) const;
    void setPluginEnabled(const QString& plugin, bool value);
    // the assistant may run the actions of the plugin that are tools (EDIT-PLUG-72); no by default
    bool getPluginTools(const QString& plugin) const;
    void setPluginTools(const QString& plugin, bool value);
    bool getPluginToolbarVisible(const QString& plugin) const;
    void setPluginToolbarVisible(const QString& plugin, bool value);
    // the interpreter paths of the Preferences by logical name
    QMap<QString, QString> getInterpreterPaths() const;
    // an empty path removes the entry
    void setInterpreterPath(const QString& name, const QString& path);

    // the changed keys of an action (EDIT-KEYS-4, docs/SHORTCUTS.md): the keys as
    // text, empty - no key; an action not stored has its default keys
    // the typed patterns replaced by their characters (EDIT-AUTO-7/8,
    // docs/AUTOREPLACE.md); the rules are stored when they differ from the default ones
    bool getAutoreplaceEnabled() const { return autoreplaceEnabled; }
    void setAutoreplaceEnabled(bool value);
    const AutoreplaceRules& getAutoreplaceRules() const { return autoreplaceRules; }
    void setAutoreplaceRules(const AutoreplaceRules& rules);

    QString getShortcut(const QString& action, bool* found = nullptr) const;
    void setShortcut(const QString& action, const QString& keys);
    void removeShortcut(const QString& action);

    // the color schemes of the text editors (EDIT-COLOR-6, docs/COLOR-SCHEMES.md): the
    // built-in ones with their changes, then the user ones; a built-in one is stored by
    // its changed colors only
    const TextSchemes& getTextSchemes() const { return textSchemes; }
    void setTextSchemes(const TextSchemes& schemes);
    // the id of the current scheme
    QString getTextScheme() const { return textScheme; }
    void setTextScheme(const QString& id);
    // the scheme of the current id, White for an unknown one
    const TextScheme& currentTextScheme() const;

signals:
    void settingsChanged();
    void recentFilesChanged();
    // the git program or Use git changed (EDIT-GIT-1)
    void gitSettingsChanged();

    void gridSettingsChanged();
    void showTransitionTextChanged(bool);
    void faSymbolsChanged(bool);
    void structureTreeChanged(bool);
    void propertiesChanged(bool);
    void changesChanged(bool);
    void outlineChanged(bool);
    void interfaceChanged(bool);
    void projectDockChanged(bool);
    void repositoryChanged(bool);
    void assistantChanged(bool);
    void serviceObjectsChanged(bool);
    void componentCommentsChanged(bool);
    void compactPinsChanged(bool);
    void loggingChanged(bool);
    void printModeChanged(bool);
    void snapModeChanged(bool);

    void fontSettingsChanged();
    // the text editor font, the canvas is not laid out again
    void editorFontChanged();
    void editorCursorChanged();
    void editorWrapChanged();
    void quantityFramesChanged();
    void textFillChanged();
    void indentChanged();
    void modeLineChanged();
    void highlightSettingsChanged();
    void renderMarkdownCommentsChanged(bool);
    void markdownPreviewChanged(bool);

    void selectionSettingsChanged();
    void autoreplaceChanged();
    // the current scheme or the colors of a scheme changed
    void textSchemeChanged();

    // the interpreters changed: the plugins rescan
    void pluginsChanged();
    // a plugin switch changed: the actions follow, no rescan (the plugin manager
    // is inside its item handler then)
    void pluginSwitchesChanged();

private:
    SettingsManager();
    SettingsManager(const SettingsManager&) = delete;
    SettingsManager& operator=(const SettingsManager&) = delete;

    bool autoreplaceEnabled = true;
    AutoreplaceRules autoreplaceRules;

    TextSchemes textSchemes;
    QString textScheme;

    // grid
    bool showGrid;
    int gridSpacing;

    // visualisation
    bool showTransitionText;
    bool showFASymbols = false;
    bool showStructureTree;
    bool showProperties;
    bool showChanges;
    bool showOutline;
    bool showInterface = true;
    bool showServiceObjects;
    bool showComponentComments;
    bool compactPins = false;
    bool loggingEnabled;
    bool showText = true;

    // modes
    bool printMode;
    bool snapMode;

    // text
    bool boldActionPrefix = true;
    bool boldEventName = true;
    bool boldTransitionEventName = true;
    bool highlightCode = true;
    bool highlightInExports = false;
    bool renderMarkdownComments = false;
    bool markdownPreview = false;
    QString fontFamily;
    int fontSizes[fontRolesCount];
    QString editorFontFamily;
    int editorFontSize = FONT_SIZE;
    bool editorBlockCursor = false;
    bool editorWrap = false;
    bool quantitiesInView = true;
    bool quantitiesInSource = true;
    int textWidth = TEXT_WIDTH_DEFAULT;
    bool fillAsYouType = false;
    int indentWidth = INDENT_WIDTH_DEFAULT;
    bool indentTabs = false;
    bool autoIndent = true;
    QString gitProgram;
    bool gitEnabled = true;
    bool showProject = true;
    QString projectsFolder;
    bool showRepository = true;
    bool showAssistant = false;
    int repositoryLayout = 0;
    bool repositoryChangedOnly = false;
    bool repositoryUntracked = true;
    bool showModeLine = true;

    // files
    QString interfaceLanguage;
    QString lastDirectory;
    QStringList recentFiles;
    QSize dialogSize;
    bool optionsExpanded;
    int exportDpi;
    QString exportFontFamily;
    QString markdownImageFolder;
    QString markdownDiagramFolder;
    bool exportSvgMetadata;

    // selection
    QColor selectionColor;
    int selectionBorderWidth;
    bool selectionInvertText;
};

// true when a gesture with these modifiers snaps: snap mode on, Alt not held
bool snapActive(Qt::KeyboardModifiers mods);
// the grid line nearest to a scene coordinate
qreal snapCoord(qreal v);
// the nearest grid line within [lo, hi]; false when there is none, the coordinate kept
bool snapWithin(qreal* v, qreal lo, qreal hi);
// round a scene point to the grid when the gesture snaps; unchanged otherwise
QPointF snapToGrid(const QPointF& p, Qt::KeyboardModifiers mods);

#endif // SETTINGS_MANAGER_H
