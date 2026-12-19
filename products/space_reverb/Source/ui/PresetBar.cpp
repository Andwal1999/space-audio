#include "PresetBar.h"
#include "../SceneParameters.h"
#include "Strings.h"
#include "Theme.h"

namespace spacereverb::ui {

using i18n::tr;
using i18n::trf;

namespace {
constexpr int kUserIdBase = 1001;
} // namespace

void IconButton::paintButton(juce::Graphics& g, bool over, bool down) {
    getLookAndFeel().drawButtonBackground(g, *this, findColour(juce::TextButton::buttonColourId), over, down);
    const auto r = getLocalBounds().toFloat().withSizeKeepingCentre(14.0f, 14.0f);
    const float x = r.getX(), y = r.getY(), w = r.getWidth(), h = r.getHeight(), cx = r.getCentreX(), cy = r.getCentreY();
    g.setColour(isEnabled() ? (over ? colours::text : colours::text.darker(0.15f)) : colours::textDim.darker(0.4f));
    const juce::PathStrokeType stroke(1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    juce::Path p;
    switch (icon) {
        case Icon::Prev: p.startNewSubPath(cx + 2.5f, y + 2.0f); p.lineTo(cx - 2.5f, cy); p.lineTo(cx + 2.5f, y + h - 2.0f); g.strokePath(p, stroke); break;
        case Icon::Next: p.startNewSubPath(cx - 2.5f, y + 2.0f); p.lineTo(cx + 2.5f, cy); p.lineTo(cx - 2.5f, y + h - 2.0f); g.strokePath(p, stroke); break;
        case Icon::More:
            for (int i = -1; i <= 1; ++i) g.fillEllipse(cx + static_cast<float>(i) * 5.0f - 1.6f, cy - 1.6f, 3.2f, 3.2f);
            break;
        case Icon::Undo:
        case Icon::Redo: {
            const bool undo = icon == Icon::Undo;
            const float sx = undo ? 1.0f : -1.0f;
            p.addCentredArc(cx, cy + 1.5f, w * 0.38f, h * 0.34f, 0.0f, undo ? -1.9f : 1.9f, undo ? 1.6f : -1.6f, true);
            g.strokePath(p, stroke);
            const float ax = cx - sx * w * 0.36f, ay = cy - 1.0f;
            juce::Path head;
            head.addTriangle(ax - sx * 3.5f, ay - 2.5f, ax + sx * 2.5f, ay - 4.5f, ax + sx * 0.5f, ay + 2.5f);
            g.fillPath(head);
            break;
        }
        case Icon::Settings: {
            for (int i = 0; i < 8; ++i) {
                const float a = static_cast<float>(i) * juce::MathConstants<float>::pi / 4.0f;
                g.drawLine(cx + std::cos(a) * 3.5f, cy + std::sin(a) * 3.5f, cx + std::cos(a) * 6.8f, cy + std::sin(a) * 6.8f, 2.4f);
            }
            g.drawEllipse(cx - 4.2f, cy - 4.2f, 8.4f, 8.4f, 1.8f);
            break;
        }
    }
    juce::ignoreUnused(x);
}

PresetBar::PresetBar(SpaceReverbProcessor& p) : processor(p) {
    box.setTooltip(tr("preset.combo.tip"));
    box.setTextWhenNothingSelected(tr("preset.none"));
    box.onChange = [this] { if (box.getSelectedId() != 0) choose(box.getSelectedId()); };
    addAndMakeVisible(box);

    prevButton.setTooltip(tr("preset.prev.tip"));
    nextButton.setTooltip(tr("preset.next.tip"));
    prevButton.onClick = [this] { step(-1); };
    nextButton.onClick = [this] { step(1); };
    saveButton.setButtonText(tr("preset.save"));
    saveButton.setTooltip(tr("preset.save.tip"));
    saveButton.onClick = [this] { askSave(); };
    moreButton.setTooltip(tr("preset.more.tip"));
    moreButton.onClick = [this] { showMoreMenu(); };

    // A/B comparison of two settings (kept while the plugin is open).
    aButton.setButtonText("A");
    bButton.setButtonText("B");
    aButton.setTooltip(tr("ab.tip"));
    bButton.setTooltip(tr("ab.tip"));
    aButton.onClick = [this] { processor.selectComparisonSlot(0); shownText.clear(); refresh(); };
    bButton.onClick = [this] { processor.selectComparisonSlot(1); shownText.clear(); refresh(); };

    undoButton.setTooltip(tr("undo.tip"));
    redoButton.setTooltip(tr("redo.tip"));
    undoButton.onClick = [this] { processor.undoManager.undo(); };
    redoButton.onClick = [this] { processor.undoManager.redo(); };

    helpButton.setButtonText("?");
    helpButton.setTooltip(tr("help.button.tip"));
    helpButton.onClick = [this] { if (onHelp) onHelp(); };
    settingsButton.setTooltip(tr("settings.tip"));
    settingsButton.onClick = [this] { if (onSettings) onSettings(); };
    for (juce::Button* b : std::initializer_list<juce::Button*>{&prevButton, &nextButton, &saveButton, &moreButton, &aButton, &bButton, &undoButton, &redoButton, &helpButton, &settingsButton})
        addAndMakeVisible(*b);

    // Mode switch, attached to the "mode" parameter (automatable, saved with the session).
    physicalButton.setButtonText(tr("mode.physical"));
    creativeButton.setButtonText(tr("mode.creative"));
    physicalButton.setTooltip(tr("mode.physical.tip"));
    creativeButton.setTooltip(tr("mode.creative.tip"));
    creativeButton.setColour(juce::TextButton::buttonOnColourId, colours::creative.withAlpha(0.55f));
    physicalButton.setColour(juce::TextButton::buttonOnColourId, colours::physical.withAlpha(0.45f));
    modeAttachment = std::make_unique<juce::ParameterAttachment>(*p.state.getParameter(pid::mode), [this](float v) {
        const bool creative = juce::roundToInt(v) == 1;
        physicalButton.setToggleState(!creative, juce::dontSendNotification);
        creativeButton.setToggleState(creative, juce::dontSendNotification);
    });
    physicalButton.onClick = [this] { modeAttachment->setValueAsCompleteGesture(0.0f); };
    creativeButton.onClick = [this] { modeAttachment->setValueAsCompleteGesture(1.0f); };
    modeAttachment->sendInitialUpdate();
    addAndMakeVisible(physicalButton);
    addAndMakeVisible(creativeButton);

    rebuildList();
    refresh();
}

PresetBar::~PresetBar() = default;

void PresetBar::rebuildList() {
    auto& pm = processor.getPresets();
    box.clear(juce::dontSendNotification);
    // Two main groups ("rozwijacze"): Instrumenty (instrument library) and Pomieszczenia (the 25 basic spaces),
    // each with its categories as submenus, then the user's presets. ComboBox finds item ids inside submenus.
    const auto& b = pm.builtins();
    auto addLibrary = [&](int library, juce::PopupMenu& target) {
        // categories in order of first appearance; a category's presets stay together even if the file interleaves them
        juce::StringArray categories;
        for (const auto& p : b)
            if (p.library == library) categories.addIfNotAlreadyThere(p.category);
        for (const auto& category : categories) {
            juce::PopupMenu sub;
            for (int i = 0; i < static_cast<int>(b.size()); ++i) {
                const auto& p = b[static_cast<std::size_t>(i)];
                if (p.library == library && p.category == category) sub.addItem(i + 1, p.name);
            }
            // the basic "Pomieszczenia" category would repeat its group name
            const bool sameAsGroup = library == 0 && category == "Pomieszczenia";
            target.addSubMenu(sameAsGroup ? tr("preset.group.realrooms") : i18n::trName(category), sub);
        }
    };
    auto* root = box.getRootMenu();
    juce::PopupMenu instruments, rooms;
    addLibrary(1, instruments);
    addLibrary(0, rooms);
    if (instruments.getNumItems() > 0) root->addSubMenu(tr("preset.group.instruments"), instruments);
    if (rooms.getNumItems() > 0) root->addSubMenu(tr("preset.group.rooms"), rooms);
    const auto& u = pm.user();
    if (!u.empty()) {
        juce::PopupMenu mine;
        for (int i = 0; i < static_cast<int>(u.size()); ++i) mine.addItem(kUserIdBase + i, u[static_cast<std::size_t>(i)].name);
        root->addSeparator();
        root->addSubMenu(tr("preset.mine"), mine);
    }
    userCount = static_cast<int>(u.size());
    shownText.clear();
    // Arrow order = menu order: instruments, rooms (each by category), then the user's presets.
    order.clear();
    for (const int library : {1, 0}) {
        juce::StringArray categories;
        for (const auto& p : b) if (p.library == library) categories.addIfNotAlreadyThere(p.category);
        for (const auto& category : categories)
            for (int i = 0; i < static_cast<int>(b.size()); ++i)
                if (b[static_cast<std::size_t>(i)].library == library && b[static_cast<std::size_t>(i)].category == category) order.push_back(i + 1);
    }
    for (int i = 0; i < static_cast<int>(u.size()); ++i) order.push_back(kUserIdBase + i);
}

void PresetBar::step(int delta) {
    if (order.empty()) return;
    auto& pm = processor.getPresets();
    const auto* current = pm.find(pm.currentName());
    int pos = -1;
    for (int i = 0; i < static_cast<int>(order.size()) && current != nullptr; ++i) {
        const int id = order[static_cast<std::size_t>(i)];
        const Preset* p = id >= kUserIdBase ? &pm.user()[static_cast<std::size_t>(id - kUserIdBase)] : &pm.builtins()[static_cast<std::size_t>(id - 1)];
        if (p == current) { pos = i; break; }
    }
    const int n = static_cast<int>(order.size());
    const int next = pos < 0 ? (delta > 0 ? 0 : n - 1) : ((pos + delta) % n + n) % n;
    choose(order[static_cast<std::size_t>(next)]);
}

void PresetBar::showMoreMenu() {
    const auto* p = processor.getPresets().find(processor.getPresets().currentName());
    juce::PopupMenu m;
    m.addItem(1, tr("preset.delete"), p != nullptr && !p->builtin);
    m.addItem(2, tr("preset.folder"));
    juce::Component::SafePointer<PresetBar> safe(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&moreButton), [safe](int r) {
        if (safe == nullptr) return;
        if (r == 1) safe->askDelete();
        if (r == 2) {
            const auto dir = PresetManager::userFolder();
            dir.createDirectory();
            dir.startAsProcess();
        }
    });
}

const Preset* PresetBar::selected() const {
    auto& pm = processor.getPresets();
    const int id = box.getSelectedId();
    if (id >= kUserIdBase && id - kUserIdBase < static_cast<int>(pm.user().size())) return &pm.user()[static_cast<std::size_t>(id - kUserIdBase)];
    if (id >= 1 && id - 1 < static_cast<int>(pm.builtins().size())) return &pm.builtins()[static_cast<std::size_t>(id - 1)];
    return pm.find(pm.currentName());
}

void PresetBar::choose(int id) {
    auto& pm = processor.getPresets();
    const Preset* p = nullptr;
    if (id >= kUserIdBase) { if (id - kUserIdBase < static_cast<int>(pm.user().size())) p = &pm.user()[static_cast<std::size_t>(id - kUserIdBase)]; }
    else if (id - 1 < static_cast<int>(pm.builtins().size())) p = &pm.builtins()[static_cast<std::size_t>(id - 1)];
    if (p == nullptr) return;
    pm.apply(*p);
    box.setTooltip(p->description.isNotEmpty() ? p->description + "\n\n" + tr("preset.combo.tip") : tr("preset.combo.tip"));
    shownText.clear();
    refresh();
}

void PresetBar::refresh() {
    auto& pm = processor.getPresets();
    const auto name = pm.currentName();
    const auto* p = pm.find(name);
    const juce::String text = name.isEmpty() ? juce::String() : (p != nullptr && pm.isModified() ? trf("preset.modified", {name}) : name);
    if (text != shownText) {
        shownText = text;
        if (text.isEmpty()) box.setSelectedId(0, juce::dontSendNotification);
        else box.setText(text, juce::dontSendNotification);
    }
    const int slot = processor.getComparisonSlot();
    aButton.setToggleState(slot == 0, juce::dontSendNotification);
    bButton.setToggleState(slot == 1, juce::dontSendNotification);
    undoButton.setEnabled(processor.undoManager.canUndo());
    redoButton.setEnabled(processor.undoManager.canRedo());
}

void PresetBar::askSave() {
    auto* w = new juce::AlertWindow(tr("preset.save.title"), tr("preset.save.prompt"), juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor("name", processor.getPresets().currentName(), tr("preset.save.name"));
    w->addButton(tr("preset.save.title"), 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton(tr("cancel"), 0, juce::KeyPress(juce::KeyPress::escapeKey));
    juce::Component::SafePointer<PresetBar> safe(this);
    w->enterModalState(true, juce::ModalCallbackFunction::create([safe, w](int result) {
        if (result != 1 || safe == nullptr) return;
        const auto name = w->getTextEditorContents("name").trim();
        if (name.isEmpty()) return;
        if (safe->processor.getPresets().userPresetExists(name)) {
            juce::AlertWindow::showAsync(juce::MessageBoxOptions().withIconType(juce::MessageBoxIconType::QuestionIcon)
                                             .withTitle(tr("preset.save.title")).withMessage(trf("preset.overwrite", {name}))
                                             .withButton(tr("yes"), 1).withButton(tr("no"), 0).withAssociatedComponent(safe.getComponent()),
                                         [safe, name](int r) { if (r == 1 && safe != nullptr) safe->save(name); });
            return;
        }
        safe->save(name);
    }), true);
}

void PresetBar::save(const juce::String& name) {
    const auto error = processor.getPresets().saveUser(name);
    if (error.isNotEmpty()) {
        juce::AlertWindow::showAsync(juce::MessageBoxOptions().withIconType(juce::MessageBoxIconType::WarningIcon)
                                         .withTitle(tr("preset.error")).withMessage(error).withButton(tr("ok"), 1), nullptr);
        return;
    }
    rebuildList();
    refresh();
}

void PresetBar::askDelete() {
    const auto* p = processor.getPresets().find(processor.getPresets().currentName());
    if (p == nullptr || p->builtin) return;
    const Preset copy = *p;
    juce::Component::SafePointer<PresetBar> safe(this);
    juce::AlertWindow::showAsync(juce::MessageBoxOptions().withIconType(juce::MessageBoxIconType::QuestionIcon)
                                     .withTitle(tr("preset.delete")).withMessage(trf("preset.delete.confirm", {copy.name}))
                                     .withButton(tr("yes"), 1).withButton(tr("no"), 0).withAssociatedComponent(this),
                                 [safe, copy](int r) {
                                     if (r != 1 || safe == nullptr) return;
                                     safe->processor.getPresets().deleteUser(copy);
                                     safe->rebuildList();
                                     safe->refresh();
                                 });
}

void PresetBar::paint(juce::Graphics& g) {
    g.fillAll(colours::panel);
    g.setColour(colours::text);
    g.setFont(juce::FontOptions(19.0f, juce::Font::bold));
    g.drawText(tr("title"), getLocalBounds().withTrimmedLeft(16).withWidth(170), juce::Justification::centredLeft);
    g.setColour(colours::outline);
    g.drawHorizontalLine(getHeight() - 1, 0.0f, static_cast<float>(getWidth()));
}

void PresetBar::resized() {
    auto r = getLocalBounds().reduced(12, 9);
    r.removeFromLeft(168);
    prevButton.setBounds(r.removeFromLeft(28));
    r.removeFromLeft(4);
    box.setBounds(r.removeFromLeft(juce::jlimit(220, 340, getWidth() / 4)));
    r.removeFromLeft(4);
    nextButton.setBounds(r.removeFromLeft(28));
    r.removeFromLeft(8);
    saveButton.setBounds(r.removeFromLeft(82));
    r.removeFromLeft(4);
    moreButton.setBounds(r.removeFromLeft(36));
    r.removeFromLeft(14);
    aButton.setBounds(r.removeFromLeft(30));
    bButton.setBounds(r.removeFromLeft(30));
    r.removeFromLeft(10);
    undoButton.setBounds(r.removeFromLeft(30));
    r.removeFromLeft(4);
    redoButton.setBounds(r.removeFromLeft(30));

    settingsButton.setBounds(r.removeFromRight(32));
    r.removeFromRight(4);
    helpButton.setBounds(r.removeFromRight(32));
    r.removeFromRight(12);
    creativeButton.setBounds(r.removeFromRight(112));
    physicalButton.setBounds(r.removeFromRight(102));
}

} // namespace spacereverb::ui
