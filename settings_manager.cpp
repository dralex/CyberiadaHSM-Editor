#include <QCoreApplication>
#include <QDir>
#include <QStandardPaths>
#include <QUuid>
#include <cmath>

#include "settings_manager.h"
#include "markdown_tools.h"

#define KEEP_DIALOGS_KEY    "assistant/keep_dialogs"
#define DIALOG_FOLDERS_KEY  "assistant/folders"
#define DIALOG_FOLDERS_MAX  200
#define DIALOG_OWNER_KEY    "assistant/owner"


// the formal comment is drawn in the comment size, so it stores nothing
static FontRole storedFontRole(FontRole role)
{
    return role == fontRoleFormalComment ? fontRoleComment : role;
}

static const char* fontSizeKey(FontRole role)
{
    switch (storedFontRole(role)) {
    case fontRoleStateTitle:  return "display/stateTitleFontSize";
    case fontRoleStateAction: return "display/stateActionFontSize";
    case fontRoleTransition:  return "display/transitionFontSize";
    default:                  return "display/commentFontSize";
    }
}

SettingsManager& SettingsManager::instance() {
    static SettingsManager instance;
    return instance;
}

bool SettingsManager::adoptSettings(QSettings& legacy, QSettings& current)
{
    if (!current.allKeys().isEmpty()) return false;
    const QStringList keys = legacy.allKeys();
    if (keys.isEmpty()) return false;
    for (const QString& key: keys) {
        current.setValue(key, legacy.value(key));
    }
    current.sync();
    return true;
}

// CYBERIADA_PRO_CONFIG_HOME moves the preferences into an ini file under that folder,
// on every system (no variable moves the registry of Windows); applied as the
// application object is created, before any setting is read
static void applyConfigHome()
{
    const QString home = qEnvironmentVariable(CONFIG_HOME_VARIABLE);
    if (home.isEmpty()) return;
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, home);
}
Q_COREAPP_STARTUP_FUNCTION(applyConfigHome)

QString SettingsManager::userDataFolder()
{
    QString home = qEnvironmentVariable(DATA_HOME_VARIABLE);
    if (home.isEmpty()) return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    const QStringList parts = QStringList() << QCoreApplication::organizationName()
                                            << QCoreApplication::applicationName();
    for (const QString& part: parts) {
        if (!part.isEmpty()) home += "/" + part;
    }
    return QDir::cleanPath(home);
}

bool SettingsManager::adoptLegacySettings(const QString& legacyApplication)
{
    // the store of the preferences, the ini file of CYBERIADA_PRO_CONFIG_HOME included
    QSettings legacy(QSettings::defaultFormat(), QSettings::UserScope,
                     QCoreApplication::organizationName(), legacyApplication);
    QSettings current;
    return adoptSettings(legacy, current);
}

bool snapActive(Qt::KeyboardModifiers mods)
{
    SettingsManager& sm = SettingsManager::instance();
    // holding Alt suspends snapping; the gesture carries the modifier, so a
    // scripted alt suspends it too (EDIT-TOOL-9)
    return sm.getSnapMode() && sm.getGridSpacing() > 0.0 && !(mods & Qt::AltModifier);
}

qreal snapCoord(qreal v)
{
    double g = SettingsManager::instance().getGridSpacing();
    return qRound(v / g) * g;
}

bool snapWithin(qreal* v, qreal lo, qreal hi)
{
    double g = SettingsManager::instance().getGridSpacing();
    qreal first = std::ceil(lo / g) * g;
    qreal last = std::floor(hi / g) * g;
    if (first > last) return false;
    *v = qBound(first, snapCoord(*v), last);
    return true;
}

QPointF snapToGrid(const QPointF& p, Qt::KeyboardModifiers mods)
{
    if (!snapActive(mods)) return p;
    return QPointF(snapCoord(p.x()), snapCoord(p.y()));
}

SettingsManager::SettingsManager() {
    load();
}

void SettingsManager::load() {
    QSettings s;

    showGrid = s.value("display/showGrid", true).toBool();
    gridSpacing = s.value("display/gridSpacing", GRID_SPACING_DEFAULT).toInt();

    showTransitionText = s.value("display/showTransitionText", true).toBool();
    showFASymbols = s.value("display/showFASymbols", false).toBool();
    showStructureTree = s.value("display/showStructureTree", true).toBool();
    showProperties = s.value("display/showProperties", true).toBool();
    showChanges = s.value("display/showChanges", true).toBool();
    showOutline = s.value("display/showOutline", true).toBool();
    showInterface = s.value("display/showInterface", true).toBool();
    showServiceObjects = s.value("display/showServiceObjects", false).toBool();
    showComponentComments = s.value("display/showComponentComments", false).toBool();
    compactPins = s.value("display/compactPins", false).toBool();
    loggingEnabled = s.value("logging/enabled", false).toBool();

    printMode = s.value("display/printMode", false).toBool();
    snapMode = s.value("display/snapMode", false).toBool();

    interfaceLanguage = s.value("interface/language", QString()).toString();

    fontFamily = s.value("display/fontFamily", QString()).toString();
    for (int role = 0; role < fontRolesCount; role++) {
        fontSizes[role] = s.value(fontSizeKey(FontRole(role)), FONT_SIZE).toInt();
    }
    editorFontFamily = s.value("display/editorFontFamily", QString()).toString();
    editorFontSize = s.value("display/editorFontSize", FONT_SIZE).toInt();
    editorBlockCursor = s.value("display/editorCursor", EDITOR_CURSOR_LINE).toString() == EDITOR_CURSOR_BLOCK;
    editorWrap = s.value("display/editorWrap", EDITOR_LINES_SCROLL).toString() == EDITOR_LINES_WRAP;
    quantitiesInView = s.value("display/quantitiesInView", true).toBool();
    quantitiesInSource = s.value("display/quantitiesInSource", true).toBool();
    textWidth = qBound(TEXT_WIDTH_MIN, s.value("editor/textWidth", TEXT_WIDTH_DEFAULT).toInt(), TEXT_WIDTH_MAX);
    fillAsYouType = s.value("editor/fillAsYouType", false).toBool();
    indentWidth = qBound(INDENT_WIDTH_MIN, s.value("editor/indentWidth", INDENT_WIDTH_DEFAULT).toInt(),
                         INDENT_WIDTH_MAX);
    indentTabs = s.value("editor/indentWith", EDITOR_INDENT_SPACES).toString() == EDITOR_INDENT_TABS;
    autoIndent = s.value("editor/autoIndent", true).toBool();
    gitProgram = s.value("git/program", QString()).toString();
    gitEnabled = s.value("git/enabled", true).toBool();
    showProject = s.value("display/showProject", true).toBool();
    projectsFolder = s.value("project/folder").toString();
    showRepository = s.value("display/showRepository", true).toBool();
    showAssistant = s.value("display/showAssistant", false).toBool();
    // the History is a tab of the Repository dock (EDIT-UI-6, 0.81): the old key goes
    s.remove("display/showHistory");
    repositoryLayout = s.value("git/layout", 0).toInt();
    repositoryChangedOnly = s.value("git/changedOnly", false).toBool();
    repositoryUntracked = s.value("git/untracked", true).toBool();
    // Ignored is off at every start, no longer stored (EDIT-GIT-5, 0.81): the old key goes
    s.remove("git/ignored");
    showModeLine = s.value("display/showModeLine", true).toBool();
    boldActionPrefix = s.value("display/boldActionPrefix", true).toBool();
    boldEventName = s.value("display/boldEventName", true).toBool();
    boldTransitionEventName = s.value("display/boldTransitionEventName", true).toBool();
    highlightCode = s.value("display/highlightCode", true).toBool();
    highlightInExports = s.value("export/highlightCode", false).toBool();
    renderMarkdownComments = s.value("display/renderMarkdownComments", false).toBool();
    markdownPreview = s.value("display/markdownPreview", false).toBool();

    lastDirectory = s.value("files/lastDirectory", QDir::currentPath()).toString();
    recentFiles = s.value("files/recentFiles").toStringList();
    // the Qt default leaves too little room for the file view
    dialogSize = s.value("files/dialogSize", QSize(1000, 680)).toSize();
    optionsExpanded = s.value("files/optionsExpanded", true).toBool();
    exportDpi = s.value("export/dpi", 96).toInt();
    exportFontFamily = s.value("export/fontFamily", QString()).toString();
    markdownImageFolder = s.value("markdown/imageFolder", MARKDOWN_IMAGE_FOLDER).toString();
    markdownDiagramFolder = s.value("markdown/diagramFolder", MARKDOWN_DIAGRAM_FOLDER).toString();
    exportSvgMetadata = s.value("export/svgMetadata", false).toBool();

    selectionColor = QColor(s.value("display/selectionColor", QColor(Qt::darkGray).name()).toString());
    selectionBorderWidth = s.value("display/selectionBorderWidth", 2).toInt();
    selectionInvertText = s.value("display/selectionInvertText", false).toBool();

    autoreplaceEnabled = s.value("autoreplace/enabled", true).toBool();
    autoreplaceRules = defaultAutoreplaceRules();
    if (s.childGroups().contains("autoreplace") && s.contains("autoreplace/rules/size")) {
        autoreplaceRules.clear();
        int n = s.beginReadArray("autoreplace/rules");
        for (int i = 0; i < n; i++) {
            s.setArrayIndex(i);
            AutoreplaceRule rule(s.value("from").toString(), s.value("to").toString(),
                                 s.value("enabled", true).toBool());
            if (!rule.from.isEmpty()) autoreplaceRules << rule;
        }
        s.endArray();
    }

    textScheme = s.value("textSchemes/current", TEXT_SCHEME_DEFAULT).toString();
    textSchemes = builtinTextSchemes();
    int n = s.beginReadArray("textSchemes/list");
    for (int i = 0; i < n; i++) {
        s.setArrayIndex(i);
        QString id = s.value("id").toString();
        TextScheme* scheme = nullptr;
        // a built-in one takes its changes, a user one starts from White
        for (TextScheme& builtin : textSchemes) {
            if (builtin.isBuiltin() && builtin.id == id) scheme = &builtin;
        }
        if (!scheme) {
            QString name = s.value("name").toString().trimmed();
            if (!id.startsWith(TEXT_SCHEME_USER_PREFIX) || name.isEmpty() ||
                findTextScheme(textSchemes, id)) {
                continue;
            }
            TextScheme user = builtinTextScheme(TEXT_SCHEME_DEFAULT);
            user.id = id;
            user.name = name;
            textSchemes << user;
            scheme = &textSchemes.last();
        }
        for (int role = 0; role < textSchemeRolesCount; role++) {
            QColor c(s.value(textSchemeRoleKey(role)).toString());
            int follows = textSchemeRoleFollows(role);
            if (!c.isValid() && !scheme->isBuiltin() && follows >= 0) c = scheme->colors[follows];
            if (c.isValid()) scheme->colors[role] = c;
        }
    }
    s.endArray();
}

void SettingsManager::loadDefaults()
{
    setShowGrid(true);
    setGridSpacing(GRID_SPACING_DEFAULT);

    setShowTransitionText(true);
    setShowFASymbols(false);
    setShowStructureTree(true);
    setShowProperties(true);
    setShowChanges(true);
    setShowOutline(true);
    setShowInterface(true);
    setShowProject(true);
    setShowRepository(true);
    setShowAssistant(false);
    setShowServiceObjects(false);
    setShowComponentComments(false);
    setCompactPins(false);
    setLoggingEnabled(false);

    setPrintMode(false);
    setSnapMode(false);
    setInterfaceLanguage(QString());

    setFontFamily(QString());
    for (int role = 0; role < fontRolesCount; role++) {
        setFontSize(FontRole(role), FONT_SIZE);
    }
    setEditorFontFamily(QString());
    setEditorFontSize(FONT_SIZE);
    setEditorBlockCursor(false);
    setEditorWrap(false);
    setQuantitiesInView(true);
    setQuantitiesInSource(true);
    setTextWidth(TEXT_WIDTH_DEFAULT);
    setFillAsYouType(false);
    setIndentWidth(INDENT_WIDTH_DEFAULT);
    setIndentTabs(false);
    setAutoIndent(true);
    setGitProgram(QString());
    setGitEnabled(true);
    setRepositoryLayout(0);
    setRepositoryChangedOnly(false);
    setShowModeLine(true);
    setBoldActionPrefix(true);
    setBoldEventName(true);
    setBoldTransitionEventName(true);
    setHighlightCode(true);
    setHighlightInExports(false);
    setRenderMarkdownComments(false);
    setMarkdownPreview(false);

    setSelectionColor(QColor(Qt::red));
    setSelectionBorderWidth(2);
    setSelectionInvertText(false);

    setAutoreplaceEnabled(true);
    setAutoreplaceRules(defaultAutoreplaceRules());

    setTextSchemes(builtinTextSchemes());
    setTextScheme(TEXT_SCHEME_DEFAULT);
}

void SettingsManager::setFontFamily(const QString& value)
{
    if (fontFamily != value) {
        fontFamily = value;
        QSettings().setValue("display/fontFamily", value);
        emit fontSettingsChanged();
    }
}

int SettingsManager::getFontSize(FontRole role) const
{
    return fontSizes[storedFontRole(role)];
}

void SettingsManager::setEditorFontFamily(const QString& value)
{
    if (editorFontFamily != value) {
        editorFontFamily = value;
        QSettings().setValue("display/editorFontFamily", value);
        emit editorFontChanged();
    }
}

void SettingsManager::setEditorFontSize(int value)
{
    if (value < FONT_SIZE_MIN || value > FONT_SIZE_MAX) return;
    if (editorFontSize != value) {
        editorFontSize = value;
        QSettings().setValue("display/editorFontSize", value);
        emit editorFontChanged();
    }
}

void SettingsManager::setEditorBlockCursor(bool value)
{
    if (editorBlockCursor != value) {
        editorBlockCursor = value;
        QSettings().setValue("display/editorCursor", value ? EDITOR_CURSOR_BLOCK : EDITOR_CURSOR_LINE);
        emit editorCursorChanged();
    }
}

void SettingsManager::setQuantitiesInView(bool value)
{
    if (quantitiesInView != value) {
        quantitiesInView = value;
        QSettings().setValue("display/quantitiesInView", value);
        emit quantityFramesChanged();
    }
}

void SettingsManager::setQuantitiesInSource(bool value)
{
    if (quantitiesInSource != value) {
        quantitiesInSource = value;
        QSettings().setValue("display/quantitiesInSource", value);
        emit quantityFramesChanged();
    }
}

void SettingsManager::setEditorWrap(bool value)
{
    if (editorWrap != value) {
        editorWrap = value;
        QSettings().setValue("display/editorWrap", value ? EDITOR_LINES_WRAP : EDITOR_LINES_SCROLL);
        emit editorWrapChanged();
    }
}

void SettingsManager::setTextWidth(int value)
{
    value = qBound(TEXT_WIDTH_MIN, value, TEXT_WIDTH_MAX);
    QSettings().setValue("editor/textWidth", value);
    overrideTextWidth(value);
}

void SettingsManager::overrideTextWidth(int value)
{
    value = qBound(TEXT_WIDTH_MIN, value, TEXT_WIDTH_MAX);
    if (textWidth != value) {
        textWidth = value;
        emit textFillChanged();
    }
}

void SettingsManager::setShowModeLine(bool value)
{
    if (showModeLine != value) {
        showModeLine = value;
        QSettings().setValue("display/showModeLine", value);
        emit modeLineChanged();
    }
}

void SettingsManager::setFillAsYouType(bool value)
{
    if (fillAsYouType != value) {
        fillAsYouType = value;
        QSettings().setValue("editor/fillAsYouType", value);
        emit textFillChanged();
    }
}

void SettingsManager::setIndentWidth(int value)
{
    value = qBound(INDENT_WIDTH_MIN, value, INDENT_WIDTH_MAX);
    QSettings().setValue("editor/indentWidth", value);
    overrideIndentWidth(value);
}

void SettingsManager::overrideIndentWidth(int value)
{
    value = qBound(INDENT_WIDTH_MIN, value, INDENT_WIDTH_MAX);
    if (indentWidth != value) {
        indentWidth = value;
        emit indentChanged();
    }
}

void SettingsManager::setIndentTabs(bool value)
{
    QSettings().setValue("editor/indentWith", value ? EDITOR_INDENT_TABS : EDITOR_INDENT_SPACES);
    overrideIndentTabs(value);
}

void SettingsManager::overrideIndentTabs(bool value)
{
    if (indentTabs != value) {
        indentTabs = value;
        emit indentChanged();
    }
}

void SettingsManager::setAutoIndent(bool value)
{
    if (autoIndent != value) {
        autoIndent = value;
        QSettings().setValue("editor/autoIndent", value);
        emit indentChanged();
    }
}

void SettingsManager::setGitProgram(const QString& value)
{
    if (gitProgram != value) {
        gitProgram = value;
        QSettings().setValue("git/program", value);
        emit gitSettingsChanged();
    }
}

void SettingsManager::setGitEnabled(bool value)
{
    if (gitEnabled != value) {
        gitEnabled = value;
        QSettings().setValue("git/enabled", value);
        emit gitSettingsChanged();
    }
}

void SettingsManager::setProjectsFolder(const QString& value)
{
    if (projectsFolder != value) {
        projectsFolder = value;
        QSettings().setValue("project/folder", value);
    }
}

void SettingsManager::setShowProject(bool value)
{
    if (showProject != value) {
        showProject = value;
        QSettings().setValue("display/showProject", value);
        emit projectDockChanged(value);
    }
}

void SettingsManager::setShowRepository(bool value)
{
    if (showRepository != value) {
        showRepository = value;
        QSettings().setValue("display/showRepository", value);
        emit repositoryChanged(value);
    }
}

void SettingsManager::setShowAssistant(bool value)
{
    if (showAssistant != value) {
        showAssistant = value;
        QSettings().setValue("display/showAssistant", value);
        emit assistantChanged(value);
    }
}

void SettingsManager::setRepositoryLayout(int value)
{
    if (repositoryLayout != value) {
        repositoryLayout = value;
        QSettings().setValue("git/layout", value);
    }
}

void SettingsManager::setRepositoryChangedOnly(bool value)
{
    if (repositoryChangedOnly != value) {
        repositoryChangedOnly = value;
        QSettings().setValue("git/changedOnly", value);
    }
}

void SettingsManager::setRepositoryUntracked(bool value)
{
    if (repositoryUntracked != value) {
        repositoryUntracked = value;
        QSettings().setValue("git/untracked", value);
    }
}

void SettingsManager::setFontSize(FontRole role, int value)
{
    if (value < FONT_SIZE_MIN || value > FONT_SIZE_MAX) return;
    FontRole stored = storedFontRole(role);
    if (fontSizes[stored] != value) {
        fontSizes[stored] = value;
        QSettings().setValue(fontSizeKey(stored), value);
        emit fontSettingsChanged();
    }
}

void SettingsManager::setBoldActionPrefix(bool value)
{
    if (boldActionPrefix != value) {
        boldActionPrefix = value;
        QSettings().setValue("display/boldActionPrefix", value);
        emit fontSettingsChanged();
    }
}

void SettingsManager::setBoldEventName(bool value)
{
    if (boldEventName != value) {
        boldEventName = value;
        QSettings().setValue("display/boldEventName", value);
        emit fontSettingsChanged();
    }
}

void SettingsManager::setBoldTransitionEventName(bool value)
{
    if (boldTransitionEventName != value) {
        boldTransitionEventName = value;
        QSettings().setValue("display/boldTransitionEventName", value);
        emit fontSettingsChanged();
    }
}

void SettingsManager::setHighlightCode(bool value)
{
    if (highlightCode != value) {
        highlightCode = value;
        QSettings().setValue("display/highlightCode", value);
        emit highlightSettingsChanged();
    }
}

void SettingsManager::setHighlightInExports(bool value)
{
    if (highlightInExports != value) {
        highlightInExports = value;
        QSettings().setValue("export/highlightCode", value);
        emit highlightSettingsChanged();
    }
}

void SettingsManager::setRenderMarkdownComments(bool value)
{
    if (renderMarkdownComments != value) {
        QSettings().setValue("display/renderMarkdownComments", value);
        overrideRenderMarkdownComments(value);
    }
}

void SettingsManager::setMarkdownPreview(bool value)
{
    if (markdownPreview != value) {
        QSettings().setValue("display/markdownPreview", value);
        overrideMarkdownPreview(value);
    }
}

void SettingsManager::overrideMarkdownPreview(bool value)
{
    if (markdownPreview != value) {
        markdownPreview = value;
        emit markdownPreviewChanged(value);
    }
}

void SettingsManager::overrideRenderMarkdownComments(bool value)
{
    if (renderMarkdownComments != value) {
        renderMarkdownComments = value;
        emit renderMarkdownCommentsChanged(value);
    }
}

void SettingsManager::setShowGrid(bool value)
{
    if (showGrid != value) {
        showGrid = value;
        QSettings().setValue("display/showGrid", value);
        emit gridSettingsChanged();
    }
}

void SettingsManager::setGridSpacing(double value)
{
    if (gridSpacing != value) {
        gridSpacing = value;
        QSettings().setValue("display/gridSpacing", value);
        emit gridSettingsChanged();
    }
}

void SettingsManager::setShowTransitionText(bool value) {
    if (showTransitionText != value) {
        showTransitionText = value;
        QSettings().setValue("display/showTransitionText", value);
        emit showTransitionTextChanged(value);
    }
}

void SettingsManager::setShowFASymbols(bool value) {
    if (showFASymbols != value) {
        showFASymbols = value;
        QSettings().setValue("display/showFASymbols", value);
        emit faSymbolsChanged(value);
    }
}

void SettingsManager::setShowStructureTree(bool value) {
    if (showStructureTree != value) {
        showStructureTree = value;
        QSettings().setValue("display/showStructureTree", value);
        emit structureTreeChanged(value);
    }
}

void SettingsManager::setShowProperties(bool value) {
    if (showProperties != value) {
        showProperties = value;
        QSettings().setValue("display/showProperties", value);
        emit propertiesChanged(value);
    }
}

void SettingsManager::setShowChanges(bool value) {
    if (showChanges != value) {
        showChanges = value;
        QSettings().setValue("display/showChanges", value);
        emit changesChanged(value);
    }
}

void SettingsManager::setShowOutline(bool value) {
    if (showOutline != value) {
        showOutline = value;
        QSettings().setValue("display/showOutline", value);
        emit outlineChanged(value);
    }
}

void SettingsManager::setShowInterface(bool value) {
    if (showInterface != value) {
        showInterface = value;
        QSettings().setValue("display/showInterface", value);
        emit interfaceChanged(value);
    }
}

void SettingsManager::setShowServiceObjects(bool value) {
    if (showServiceObjects != value) {
        showServiceObjects = value;
        QSettings().setValue("display/showServiceObjects", value);
        emit serviceObjectsChanged(value);
    }
}

void SettingsManager::setShowComponentComments(bool value) {
    if (showComponentComments != value) {
        showComponentComments = value;
        QSettings().setValue("display/showComponentComments", value);
        emit componentCommentsChanged(value);
    }
}

void SettingsManager::setCompactPins(bool value) {
    if (compactPins != value) {
        compactPins = value;
        QSettings().setValue("display/compactPins", value);
        emit compactPinsChanged(value);
    }
}

void SettingsManager::setLoggingEnabled(bool value) {
    if (loggingEnabled != value) {
        loggingEnabled = value;
        QSettings().setValue("logging/enabled", value);
        emit loggingChanged(value);
    }
}

void SettingsManager::setPrintMode(bool value) {
    if (printMode != value) {
        printMode = value;
        QSettings().setValue("display/printMode", value);
        emit printModeChanged(value);
    }
}

void SettingsManager::setInterfaceLanguage(const QString& value)
{
    if (interfaceLanguage != value) {
        interfaceLanguage = value;
        QSettings().setValue("interface/language", value);
    }
}

void SettingsManager::setSnapMode(bool value)
{
    if (snapMode != value) {
        snapMode = value;
        QSettings().setValue("display/snapMode", value);
        emit snapModeChanged(value);
    }
}

void SettingsManager::setLastDirectory(const QString& value)
{
    if (lastDirectory != value) {
        lastDirectory = value;
        QSettings().setValue("files/lastDirectory", value);
    }
}

void SettingsManager::addRecentFile(const QString& path)
{
    if (path.isEmpty()) return;
    recentFiles.removeAll(path);      // move an existing entry to the front
    recentFiles.prepend(path);
    const int maxRecent = 10;
    while (recentFiles.size() > maxRecent) recentFiles.removeLast();
    QSettings().setValue("files/recentFiles", recentFiles);
    emit recentFilesChanged();
}

void SettingsManager::clearRecentFiles()
{
    if (recentFiles.isEmpty()) return;
    recentFiles.clear();
    QSettings().setValue("files/recentFiles", recentFiles);
    emit recentFilesChanged();
}

void SettingsManager::setDialogSize(const QSize& value)
{
    if (dialogSize != value && value.isValid()) {
        dialogSize = value;
        QSettings().setValue("files/dialogSize", value);
    }
}

void SettingsManager::setOptionsExpanded(bool value)
{
    if (optionsExpanded != value) {
        optionsExpanded = value;
        QSettings().setValue("files/optionsExpanded", value);
    }
}

void SettingsManager::setExportDpi(int value)
{
    if (exportDpi != value) {
        exportDpi = value;
        QSettings().setValue("export/dpi", value);
    }
}

void SettingsManager::setExportFontFamily(const QString& value)
{
    if (exportFontFamily != value) {
        exportFontFamily = value;
        QSettings().setValue("export/fontFamily", value);
    }
}

void SettingsManager::setExportSvgMetadata(bool value)
{
    if (exportSvgMetadata != value) {
        exportSvgMetadata = value;
        QSettings().setValue("export/svgMetadata", value);
    }
}

void SettingsManager::setMarkdownDiagramFolder(const QString& value)
{
    if (markdownDiagramFolder != value) {
        markdownDiagramFolder = value;
        QSettings().setValue("markdown/diagramFolder", value);
    }
}

void SettingsManager::setMarkdownImageFolder(const QString& value)
{
    if (markdownImageFolder != value) {
        markdownImageFolder = value;
        QSettings().setValue("markdown/imageFolder", value);
    }
}

void SettingsManager::overrideFontFamily(const QString& value)
{
    // no persistence: set the in-memory family and let the text items re-apply
    fontFamily = value;
    emit fontSettingsChanged();
}

void SettingsManager::setSelectionColor(QColor value)
{
    if (selectionColor != value) {
        selectionColor = value;
        QSettings().setValue("display/selectionColor", value);
        emit selectionSettingsChanged();
    }
}

void SettingsManager::setSelectionBorderWidth(int value)
{
    if (selectionBorderWidth != value) {
        selectionBorderWidth = value;
        QSettings().setValue("display/selectionBorderWidth", value);
        emit selectionSettingsChanged();
    }
}

void SettingsManager::setSelectionInvertText(bool value)
{
    if (selectionInvertText != value) {
        selectionInvertText = value;
        QSettings().setValue("display/selectionInvertText", value);
        emit selectionSettingsChanged();
    }
}

static QString pluginKey(const QString& plugin, const QString& rest)
{
    return QString("plugins/%1/%2").arg(plugin, rest);
}

QString SettingsManager::getPluginValue(const QString& plugin, const QString& parameter,
                                        bool* found) const
{
    QSettings s;
    QString key = pluginKey(plugin, "values/" + parameter);
    if (found) *found = s.contains(key);
    return s.value(key).toString();
}

void SettingsManager::setPluginValue(const QString& plugin, const QString& parameter,
                                     const QString& value)
{
    QSettings().setValue(pluginKey(plugin, "values/" + parameter), value);
}

QString SettingsManager::getPluginDocumentValue(const QString& plugin, const QString& document,
                                                const QString& parameter, bool* found) const
{
    QSettings s;
    QString key = pluginKey(plugin, QString("documents/%1/%2").arg(document, parameter));
    if (found) *found = s.contains(key);
    return s.value(key).toString();
}

void SettingsManager::setPluginDocumentValue(const QString& plugin, const QString& document,
                                             const QString& parameter, const QString& value)
{
    QSettings().setValue(pluginKey(plugin, QString("documents/%1/%2").arg(document, parameter)), value);
}

bool SettingsManager::getPluginEnabled(const QString& plugin) const
{
    return QSettings().value(pluginKey(plugin, "enabled"), true).toBool();
}

void SettingsManager::setPluginEnabled(const QString& plugin, bool value)
{
    if (getPluginEnabled(plugin) != value) {
        QSettings().setValue(pluginKey(plugin, "enabled"), value);
        emit pluginSwitchesChanged();
    }
}

bool SettingsManager::getKeepDialogs() const
{
    return QSettings().value(KEEP_DIALOGS_KEY, true).toBool();
}

void SettingsManager::setKeepDialogs(bool value)
{
    QSettings().setValue(KEEP_DIALOGS_KEY, value);
}

QStringList SettingsManager::getDialogFolders() const
{
    return QSettings().value(DIALOG_FOLDERS_KEY).toStringList();
}

void SettingsManager::addDialogFolder(const QString& folder)
{
    QStringList folders = getDialogFolders();
    if (folders.value(0) == folder) return;
    folders.removeAll(folder);
    folders.prepend(folder);
    QSettings().setValue(DIALOG_FOLDERS_KEY, QStringList(folders.mid(0, DIALOG_FOLDERS_MAX)));
}

QString SettingsManager::getDialogOwner()
{
    QString owner = QSettings().value(DIALOG_OWNER_KEY).toString();
    if (owner.isEmpty()) {
        owner = QUuid::createUuid().toString(QUuid::WithoutBraces);
        QSettings().setValue(DIALOG_OWNER_KEY, owner);
    }
    return owner;
}

bool SettingsManager::getPluginTools(const QString& plugin) const
{
    return QSettings().value(pluginKey(plugin, "tools"), false).toBool();
}

void SettingsManager::setPluginTools(const QString& plugin, bool value)
{
    QSettings().setValue(pluginKey(plugin, "tools"), value);
}

bool SettingsManager::getPluginToolbarVisible(const QString& plugin) const
{
    return QSettings().value(pluginKey(plugin, "toolbar"), true).toBool();
}

void SettingsManager::setPluginToolbarVisible(const QString& plugin, bool value)
{
    QSettings().setValue(pluginKey(plugin, "toolbar"), value);
}

QMap<QString, QString> SettingsManager::getInterpreterPaths() const
{
    QSettings s;
    QMap<QString, QString> paths;
    s.beginGroup("plugin-interpreters");
    for (const QString& name: s.childKeys()) paths.insert(name, s.value(name).toString());
    s.endGroup();
    return paths;
}

void SettingsManager::setInterpreterPath(const QString& name, const QString& path)
{
    QSettings s;
    QString key = "plugin-interpreters/" + name;
    if (s.value(key).toString() == path) return;
    if (path.isEmpty()) s.remove(key);
    else s.setValue(key, path);
    emit pluginsChanged();
}

static QString shortcutKey(const QString& action)
{
    return "shortcuts/" + action;
}

QString SettingsManager::getShortcut(const QString& action, bool* found) const
{
    QSettings s;
    QString key = shortcutKey(action);
    if (found) *found = s.contains(key);
    return s.value(key).toString();
}

void SettingsManager::setShortcut(const QString& action, const QString& keys)
{
    QSettings().setValue(shortcutKey(action), keys);
}

void SettingsManager::removeShortcut(const QString& action)
{
    QSettings().remove(shortcutKey(action));
}

void SettingsManager::setAutoreplaceEnabled(bool value)
{
    if (autoreplaceEnabled != value) {
        autoreplaceEnabled = value;
        QSettings().setValue("autoreplace/enabled", value);
        emit autoreplaceChanged();
    }
}

void SettingsManager::setAutoreplaceRules(const AutoreplaceRules& rules)
{
    if (autoreplaceRules == rules) return;
    autoreplaceRules = rules;
    QSettings s;
    s.remove("autoreplace/rules");
    // the default rules are not stored: they follow the editor
    if (rules != defaultAutoreplaceRules()) {
        s.beginWriteArray("autoreplace/rules", rules.size());
        for (int i = 0; i < rules.size(); i++) {
            s.setArrayIndex(i);
            s.setValue("from", rules[i].from);
            s.setValue("to", rules[i].to);
            s.setValue("enabled", rules[i].enabled);
        }
        s.endArray();
    }
    emit autoreplaceChanged();
}

void SettingsManager::setTextSchemes(const TextSchemes& schemes)
{
    // every built-in one first, then the user ones as given
    TextSchemes list;
    for (const TextScheme& builtin : builtinTextSchemes()) {
        const TextScheme* given = findTextScheme(schemes, builtin.id);
        TextScheme scheme = given ? *given : builtin;
        scheme.name = builtin.name;
        list << scheme;
    }
    for (const TextScheme& scheme : schemes) {
        if (!scheme.isBuiltin() && !findTextScheme(list, scheme.id)) list << scheme;
    }
    if (list == textSchemes) return;
    textSchemes = list;
    QSettings s;
    s.remove("textSchemes/list");
    s.beginWriteArray("textSchemes/list");
    int index = 0;
    for (const TextScheme& scheme : list) {
        const TextScheme& base = builtinTextScheme(scheme.isBuiltin() ? scheme.id : TEXT_SCHEME_DEFAULT);
        if (scheme.isBuiltin() && scheme.sameColors(base)) continue;
        s.setArrayIndex(index++);
        s.setValue("id", scheme.id);
        if (!scheme.isBuiltin()) s.setValue("name", scheme.name);
        for (int role = 0; role < textSchemeRolesCount; role++) {
            if (scheme.isBuiltin() && scheme.colors[role] == base.colors[role]) continue;
            s.setValue(textSchemeRoleKey(role), scheme.colors[role].name());
        }
    }
    s.endArray();
    // nothing differs from the built-in ones: nothing stored
    if (!index) s.remove("textSchemes/list");
    emit textSchemeChanged();
}

void SettingsManager::setTextScheme(const QString& id)
{
    if (textScheme == id) return;
    textScheme = id;
    QSettings().setValue("textSchemes/current", id);
    emit textSchemeChanged();
}

const TextScheme& SettingsManager::currentTextScheme() const
{
    const TextScheme* scheme = findTextScheme(textSchemes, textScheme);
    return scheme ? *scheme : textSchemes.first();
}
