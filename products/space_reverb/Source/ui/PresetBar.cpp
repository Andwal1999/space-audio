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

PresetBar::PresetBar(SpaceReverbProcessor& p) : processor(p) {
    for (auto* l : {&presetLabel, &modeLabel}) {
        l->setFont(juce::FontOptions(11.5f, juce::Font::bold));
        l->setColour(juce::Label::textColourId, colours::textDim);
        l->setJustificationType(juce::Justification::centredRight);
        addAndMakeVisible(*l);
    }
    presetLabel.setText(tr("preset.label"), juce::dontSendNotification);
    modeLabel.setText(tr("mode.label"), juce::dontSendNotification);

    box.setTooltip(tr("preset.combo.tip"));
    box.setTextWhenNothingSelected(tr("preset.none"));
    box.onChange = [this] { if (box.getSelectedId() != 0) choose(box.getSelectedId()); };
    addAndMakeVisible(box);

    saveButton.setButtonText(tr("preset.save"));
    deleteButton.setButtonText(tr("preset.delete"));
    folderButton.setButtonText(tr("preset.folder"));
    saveButton.setTooltip(tr("preset.save.tip"));
    deleteButton.setTooltip(tr("preset.delete.tip"));
    folderButton.setTooltip(tr("preset.folder.tip"));
    saveButton.onClick = [this] { askSave(); };
    deleteButton.onClick = [this] { askDelete(); };
    folderButton.onClick = [] {
        const auto dir = PresetManager::userFolder();
        dir.createDirectory();
        dir.startAsProcess();
    };
    for (auto* b : {&saveButton, &deleteButton, &folderButton}) addAndMakeVisible(*b);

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
    juce::String category;
    const auto& b = pm.builtins();
    for (int i = 0; i < static_cast<int>(b.size()); ++i) {
        const auto& p = b[static_cast<std::size_t>(i)];
        if (p.category != category) {
            category = p.category;
            box.addSectionHeading(i18n::trName(category));
        }
        box.addItem(p.name, i + 1);
    }
    const auto& u = pm.user();
    if (!u.empty()) box.addSectionHeading(tr("preset.mine"));
    for (int i = 0; i < static_cast<int>(u.size()); ++i) box.addItem(u[static_cast<std::size_t>(i)].name, kUserIdBase + i);
    userCount = static_cast<int>(u.size());
    shownText.clear();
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
    deleteButton.setEnabled(p != nullptr && !p->builtin);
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
    g.setColour(colours::outline);
    g.drawHorizontalLine(getHeight() - 1, 0.0f, static_cast<float>(getWidth()));
}

void PresetBar::resized() {
    auto r = getLocalBounds().reduced(12, 6);
    presetLabel.setBounds(r.removeFromLeft(56));
    r.removeFromLeft(6);
    box.setBounds(r.removeFromLeft(juce::jlimit(220, 360, getWidth() / 4)));
    r.removeFromLeft(6);
    saveButton.setBounds(r.removeFromLeft(90));
    r.removeFromLeft(4);
    deleteButton.setBounds(r.removeFromLeft(64));
    r.removeFromLeft(4);
    folderButton.setBounds(r.removeFromLeft(64));
    creativeButton.setBounds(r.removeFromRight(120));
    r.removeFromRight(4);
    physicalButton.setBounds(r.removeFromRight(110));
    r.removeFromRight(6);
    modeLabel.setBounds(r.removeFromRight(48));
}

} // namespace spacereverb::ui
