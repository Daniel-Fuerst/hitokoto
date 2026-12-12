// SPDX-License-Identifier: GPL-3.0-or-later
// The editing surface: a QTextEdit whose document is the only copy of the text (ADR 0002) and is
// laid out by BlockLayout (ADR 0003). Rendering comes from the core through BlockStyler; this
// class adds the cursor-aware reveal, bullet drawing and click handling.
#pragma once

#include "block_layout.hpp"
#include "block_styler.hpp"
#include "editor_painters.hpp"
#include "hitokoto/core/paste.hpp"
#include "hitokoto/core/settings.hpp"
#include "hitokoto/core/theme.hpp"
#include "list_editing.hpp"
#include "theme_manager.hpp"

#include <QPointF>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextEdit>

#include <vector>

#include <memory>
#include <optional>

class QMimeData;
class QPainter;

class QTableView;

namespace hitokoto::ui {

class FloatingToolbar;
class MathBlockEmbedder;
class PropertiesEmbedder;
class SettingsMenu;
class SmoothScroller;
class TableEmbedder;
class ViewAnchor;

class EditorWidget : public QTextEdit {
    Q_OBJECT
public:
    explicit EditorWidget(const core::ElementRegistry& registry, QWidget* parent = nullptr);
    ~EditorWidget() override;

    void applyTheme(const core::Theme& theme);

    [[nodiscard]] BlockStyler& styler() noexcept { return *styler_; }
    /// Between contentsChange and contentsChanged of the document: the layout may not know the new
    /// lines yet.
    [[nodiscard]] bool insideEdit() const noexcept { return insideEdit_; }
    /// The table view showing the table whose lines include `blockNumber`; null if the line is not
    /// in a table or the table shows its source (S018).
    [[nodiscard]] QTableView* tableViewAt(int blockNumber) const;
    /// Whether the table whose lines include `blockNumber` shows its Markdown lines (S018).
    [[nodiscard]] bool isTableSourceShown(int blockNumber) const;
    /// The document layout (ADR 0003).
    [[nodiscard]] BlockLayout* blockLayout() const noexcept { return layout_; }
    /// Counts real text edits (not formatting); used to decide whether a save is current.
    [[nodiscard]] quint64 editCount() const noexcept { return editCount_; }
    /// How often the reading position was restored after a new width or theme (instrumentation for
    /// tests, S033 review O3).
    [[nodiscard]] quint64 anchorRestores() const noexcept;
    /// First and last block number on screen.
    [[nodiscard]] std::pair<int, int> visibleBlockRange() const;
    /// S047: the display math blocks shown typeset, for tests.
    [[nodiscard]] const MathBlockEmbedder& mathBlocks() const noexcept { return *mathBlocks_; }
    /// The language badge painted on `block` (an opening fence while concealed), else empty (S021).
    [[nodiscard]] QString codeBlockBadge(const QTextBlock& block);
    /// S024: the properties block shown in place of the front matter; null while there is none, the
    /// YAML shows, or the toggle is off.
    [[nodiscard]] QWidget* propertiesView() const;
    /// S024: the badge after the first line of front matter that is not shown as properties
    /// ("Invalid YAML (line n): reason"), else empty.
    [[nodiscard]] QString frontMatterBadge() const;
    /// S024 review O2: front matter as a properties block (on) or as plain text, as in S023 (off).
    void setFrontMatterAsProperties(bool on);
    /// S052: the box of the task item on block `blockNumber` in viewport coordinates; empty if the
    /// line is no task item or not laid out.
    [[nodiscard]] QRectF checkboxRect(int blockNumber);
    [[nodiscard]] bool frontMatterAsProperties() const noexcept { return frontMatterAsProperties_; }
    /// S028 review O8: a table with lines in [first, last] shows its source while the find bar's
    /// current match is there; `untilCaretLeaves` (after Escape): until the caret and the anchor
    /// have left it. first < 0 releases it.
    void setFindHold(int first, int last, bool untilCaretLeaves);
    /// S028: scrolls so that document position `position` is on screen, without moving the caret.
    void showPosition(int position);
    /// After opening a file (`loaded`: all of it is in): the caret below closed front matter, else at
    /// the start of the document (S024).
    void placeCaretAfterOpening(bool loaded);
    /// Undo and Redo of the Edit menu: they change the text at the caret as a key does, and the view
    /// follows the caret through them (S033 review O5).
    void undoEdit();
    void redoEdit();
    /// The anchor URL at viewport point `pos`, or empty (S022).
    [[nodiscard]] QString anchorAt(const QPoint& pos) const;
    /// Merged character format at viewport point `pos` (S022).
    [[nodiscard]] QTextCharFormat formatAt(const QPoint& pos) const;
    /// S026: the floating toolbar on the right-hand side of the editor.
    [[nodiscard]] FloatingToolbar* floatingToolbar() const noexcept { return toolbar_; }
    /// Non-modal floating settings menu anchored beside the floating toolbar.
    [[nodiscard]] SettingsMenu* settingsMenu() const noexcept { return settingsMenu_; }
    void toggleSettingsMenu();
    void setSettingsMenuOpen(bool open);
    void setThemeConfigDir(const QString& dir);
    [[nodiscard]] const QString& themeConfigDir() const noexcept { return themeConfigDir_; }
    void setActiveThemePath(const QString& path);
    [[nodiscard]] const QString& activeThemePath() const noexcept { return activeThemePath_; }
    [[nodiscard]] const core::Theme& currentTheme() const noexcept { return currentTheme_; }
    void refreshAvailableThemes();
    /// S026: inserts a 2-column × 1-body-row table and focuses its first header cell.
    void insertTable();
    /// S026: wraps the selection in single backticks, or inserts `` `` `` with the caret inside.
    void insertInlineCode();
    /// S027: whether smooth scrolling on mouse wheel events is enabled.
    [[nodiscard]] bool isSmoothScrollingEnabled() const noexcept { return smoothScrolling_; }
    /// S027: enable or disable smooth scrolling on mouse wheel events.
    void setSmoothScrolling(bool on);
    /// S027: the vertical smooth scroller.
    [[nodiscard]] SmoothScroller* smoothScroller() const noexcept { return verticalScroller_; }
    /// S031: pastes the clipboard's plain text without converting tables (Paste as Plain Text).
    void pasteAsPlainText();
    /// S031: whether the clipboard holds plain text to paste.
    [[nodiscard]] static bool canPastePlainText();
    /// S031 review (code) O9: the format that marks a copy made in hitokoto, whose paste skips the
    /// HTML. Since S041 (decision 5) a paste with it takes the copy's Markdown.
    [[nodiscard]] static QString ownCopyFormat();
    /// S041, decision 1: hitokoto's own copy of `markdown`, the selected text of the file, in
    /// `text/plain` and `text/markdown` (UTF-8), with the marker (ownCopyFormat); no HTML.
    [[nodiscard]] static QMimeData* ownCopyData(const QString& markdown);
    /// S031: the text of a paste or drop that does not convert: its plain text, or its Markdown
    /// as it is written if it holds no plain text; null without either. hitokoto's own copy gives
    /// its Markdown (S041, decision 5). The editor and the cell editors insert this and never hand
    /// Qt the data itself: Qt reads data whose first format is text/markdown as Markdown and
    /// inserts what it shows of it.
    [[nodiscard]] static QString pastedText(const QMimeData* source);

signals:
    void painted();
    void themeEntrySelected(const hitokoto::ui::ThemeEntry& entry);
    void savedThemeLoaded(const hitokoto::core::Theme& theme);
    void settingsLoaded(const hitokoto::core::Settings& settings);
    /// S039: config.toml was read with problems (one line each); emitted once per setThemeConfigDir.
    void settingsProblemsFound(const QString& path, const QStringList& problems);
    /// S043: the user turned smooth scrolling on or off in the settings flyout.
    void smoothScrollingChosen(bool on);

protected:
    bool viewportEvent(QEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void inputMethodEvent(QInputMethodEvent* event) override;
    [[nodiscard]] QMimeData* createMimeDataFromSelection() const override;
    void insertFromMimeData(const QMimeData* source) override;
    void dropEvent(QDropEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void scrollContentsBy(int dx, int dy) override;

private:
    friend class TableEmbedder;
    friend class PropertiesEmbedder;

    // Block geometry as QPlainTextEdit offered it: document coordinates, and the offset that maps
    // them into the viewport.
    [[nodiscard]] QRectF blockBoundingGeometry(const QTextBlock& block) const;
    [[nodiscard]] QPointF contentOffset() const;
    [[nodiscard]] QTextBlock firstVisibleBlock() const;

    void updateReveal();
    void updateMargins();
    void positionToolbar();
    [[nodiscard]] int availableTableWidth() const;
    void paintCodeBlockPanels();
    void paintDecorations();
    /// S047: the panels of typeset display formulas and the bars of those that failed.
    void paintDisplayFormulas(QPainter& painter, QPointF offset, qreal bottom);
    /// S046: the selection and find highlights typeset formulas take (decision 6).
    [[nodiscard]] std::vector<FormulaHighlight> formulaHighlightRanges() const;
    /// Enter, Tab and Shift+Tab in bullet items (S003), through list_.
    bool handleBulletKey(QKeyEvent* event);
    /// S052: the block whose task box is at `pos` (viewport coordinates), or an invalid block.
    [[nodiscard]] QTextBlock checkboxAt(QPoint pos);
    /// S052: whether `block` is shown as a task item with its box.
    [[nodiscard]] bool showsCheckbox(const QTextBlock& block);
    /// S052: writes the other state of the box of `block`'s task item, one undo step.
    void toggleTask(const QTextBlock& block);
    /// S052, decision 4: the caret never stands in the hidden prefix of a task item.
    void keepCaretOutOfTaskBox();
    /// S052, decision 4: Left and Backspace at the start of a task item's text.
    bool handleTaskKey(QKeyEvent* event);
    /// S009 for S047: Left (and word left) from the start of the line below a typeset `$$` block
    /// moves one character (word) back into the block's closing line.
    bool handleMathBlockKey(QKeyEvent* event);
    /// keyPressEvent for a key whose text may enter the document as it is (text_input.hpp).
    void pressKey(QKeyEvent* event);
    /// S031: pastes the tables of `source` as Markdown tables, if the paste converts; returns
    /// false if it stays plain text (no table that counts, or the caret is in a code block, front
    /// matter or a table's lines).
    bool pasteTables(const QMimeData* source);
    /// S041, decision 5: pastes hitokoto's own copy as a table block if its Markdown is exactly one
    /// table; false otherwise (then it is inserted as text).
    bool pasteOwnTable(const QMimeData* source);
    /// S031: places converted blocks at the caret, replacing the selection, in one undo step.
    void placeBlocks(const std::vector<core::PasteBlock>& blocks);

    BlockLayout* layout_ = nullptr;
    bool insideEdit_ = false;           ///< between contentsChange and contentsChanged of the document
    bool propertiesClickHeld_ = false;  ///< a click in front-matter source protected by the properties view
    bool movingCaretOutOfBox_ = false;  ///< keepCaretOutOfTaskBox() is placing the caret (S052)
    ViewAnchor* view_ = nullptr;        ///< the reading position and the followed caret (S033)
    BlockStyler* styler_ = nullptr;
    ListEditing list_{[this](const QTextBlock& block) { return styler_->renderFor(block).codeBlock; },
                      [this](const QTextBlock& block) { return styler_->blockStateBefore(block); }};
    std::unique_ptr<TableEmbedder> tables_;
    std::unique_ptr<PropertiesEmbedder> properties_;
    std::unique_ptr<MathBlockEmbedder> mathBlocks_;  ///< S047: display formulas
    FloatingToolbar* toolbar_ = nullptr;
    SettingsMenu* settingsMenu_ = nullptr;
    SmoothScroller* verticalScroller_ = nullptr;
    QString themeConfigDir_;
    QString activeThemePath_;
    core::Theme currentTheme_{core::builtinTheme(core::ColorScheme::Light)};
    bool smoothScrolling_ = true;
    bool frontMatterAsProperties_ = true;
    double padding_ = 0;
    double maxWidth_ = 0;
    quint64 editCount_ = 0;
    bool plainPaste_ = false;  ///< S031: inside a drop or Paste as Plain Text: no conversion
};

}  // namespace hitokoto::ui
