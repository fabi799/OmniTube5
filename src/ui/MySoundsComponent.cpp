#include "ui/MySoundsComponent.h"
#include "amplitube/PresetBackup.h"
#include "amplitube/StandaloneLauncher.h"
#include "ui/OmniLookAndFeel.h"

namespace omnitube::ui
{
int MySoundsComponent::ScenesListModel::getNumRows()
{
    return static_cast<int>(owner.filteredScenes.size());
}

void MySoundsComponent::ScenesListModel::paintListBoxItem(int rowNumber,
                                                          juce::Graphics& g,
                                                          int width,
                                                          int height,
                                                          bool rowIsSelected)
{
    if (rowNumber < 0 || rowNumber >= static_cast<int>(owner.filteredScenes.size()))
        return;

    const auto& s = owner.filteredScenes[static_cast<size_t>(rowNumber)];
    g.fillAll(rowIsSelected ? colors::kAmber.withAlpha(0.22f)
                            : ((rowNumber % 2 == 0) ? colors::kPanel : colors::kBackground));

    g.setColour(s.favorite ? colors::kAmber : colors::kTextPrimary);
    g.setFont(juce::FontOptions(13.5f, s.favorite ? juce::Font::bold : juce::Font::plain));

    juce::String line;
    line << (s.favorite ? "[*] " : "    ")
         << s.name
         << "  |  " << s.category
         << "  |  " << s.tuning
         << "  |  " << s.guitarName;
    if (s.pluginId.isNotEmpty())
        line << "  |  " << s.pluginId;
    if (s.pluginVersion.isNotEmpty())
        line << (s.pluginId.isNotEmpty() ? " v" : "  |  v") << s.pluginVersion;
    if (s.originalPresetHint.isNotEmpty())
        line << "  |  Preset: " << s.originalPresetHint;

    g.drawText(line, 8, 0, width - 16, height, juce::Justification::centredLeft, true);
}

void MySoundsComponent::ScenesListModel::listBoxItemDoubleClicked(int row, const juce::MouseEvent&)
{
    if (row >= 0 && row < static_cast<int>(owner.filteredScenes.size()))
        owner.handleLoadSelectedScene();
}

void MySoundsComponent::ScenesListModel::selectedRowsChanged(int)
{
    owner.updateActionButtons();
}

int MySoundsComponent::PresetsListModel::getNumRows()
{
    return static_cast<int>(owner.filteredPresets.size());
}

void MySoundsComponent::PresetsListModel::paintListBoxItem(int rowNumber,
                                                           juce::Graphics& g,
                                                           int width,
                                                           int height,
                                                           bool rowIsSelected)
{
    if (rowNumber < 0 || rowNumber >= static_cast<int>(owner.filteredPresets.size()))
        return;

    const auto& p = owner.filteredPresets[static_cast<size_t>(rowNumber)];
    g.fillAll(rowIsSelected ? colors::kCopper.withAlpha(0.25f)
                            : ((rowNumber % 2 == 0) ? colors::kPanel : colors::kBackground));

    g.setColour(p.isCloudPlaceholder ? colors::kTextSecondary : colors::kTextPrimary);
    g.setFont(juce::FontOptions(13.0f));

    juce::String line;
    line << p.displayName
         << "  |  " << (p.relativeFolder.isNotEmpty() ? p.relativeFolder : juce::String("(Raiz)"))
         << "  |  " << (p.isCloudPlaceholder ? "Solo en la nube (OneDrive)" : "Local")
         << "  |  " << p.lastModified.formatted("%Y-%m-%d %H:%M");

    g.drawText(line, 8, 0, width - 16, height, juce::Justification::centredLeft, true);
}

void MySoundsComponent::PresetsListModel::selectedRowsChanged(int lastRowSelected)
{
    if (lastRowSelected >= 0 && lastRowSelected < static_cast<int>(owner.filteredPresets.size()))
    {
        if (owner.onSelectPresetHint)
            owner.onSelectPresetHint(owner.filteredPresets[static_cast<size_t>(lastRowSelected)].displayName);
    }
}

MySoundsComponent::MySoundsComponent(const AppPaths& paths,
                                     SceneManager& sceneMgr,
                                     const juce::File& initialPresetsDir)
    : appPaths(paths),
      sceneManager(sceneMgr),
      currentPresetsDir(initialPresetsDir)
{
    scenesHeaderLabel.setText("Escenas guardadas en OmniTube 5", juce::dontSendNotification);
    scenesHeaderLabel.setFont(juce::FontOptions(15.5f, juce::Font::bold));
    scenesHeaderLabel.setColour(juce::Label::textColourId, colors::kAmber);
    addAndMakeVisible(scenesHeaderLabel);

    sceneSearchBox.setTextToShowWhenEmpty("Buscar escenas por nombre, etiqueta, afinacion o nota...",
                                          colors::kTextSecondary);
    sceneSearchBox.onTextChange = [this] { applySceneFilter(); };
    addAndMakeVisible(sceneSearchBox);

    categoryFilterBox.addItem("Todas", 1);
    const auto cats = SceneManager::getStandardCategories();
    for (int i = 0; i < cats.size(); ++i)
        categoryFilterBox.addItem(cats[i], i + 2);
    categoryFilterBox.setSelectedId(1, juce::dontSendNotification);
    categoryFilterBox.onChange = [this] { applySceneFilter(); };
    addAndMakeVisible(categoryFilterBox);

    favoritesOnlyToggle.setButtonText("Solo favoritos");
    favoritesOnlyToggle.onClick = [this] { applySceneFilter(); };
    addAndMakeVisible(favoritesOnlyToggle);

    scenesListBox.setModel(&scenesModel);
    scenesListBox.setRowHeight(26);
    scenesListBox.setColour(juce::ListBox::backgroundColourId, colors::kPanel);
    scenesListBox.setColour(juce::ListBox::outlineColourId, colors::kPanelBorder);
    scenesListBox.setOutlineThickness(1);
    addAndMakeVisible(scenesListBox);

    loadSceneButton.setButtonText("Cargar escena");
    loadSceneButton.onClick = [this] { handleLoadSelectedScene(); };
    addAndMakeVisible(loadSceneButton);

    favoriteButton.setButtonText("Favorito");
    favoriteButton.onClick = [this] { handleToggleFavorite(); };
    addAndMakeVisible(favoriteButton);

    duplicateButton.setButtonText("Duplicar");
    duplicateButton.onClick = [this] { handleDuplicateScene(); };
    addAndMakeVisible(duplicateButton);

    exportButton.setButtonText("Exportar...");
    exportButton.onClick = [this] { handleExportScene(); };
    addAndMakeVisible(exportButton);

    importButton.setButtonText("Importar...");
    importButton.onClick = [this] { handleImportScene(); };
    addAndMakeVisible(importButton);

    deleteButton.setButtonText("Eliminar");
    deleteButton.onClick = [this] { handleDeleteScene(); };
    addAndMakeVisible(deleteButton);

    statusLabel.setFont(juce::FontOptions(12.5f));
    statusLabel.setColour(juce::Label::textColourId, colors::kTextSecondary);
    addAndMakeVisible(statusLabel);

    // Read-only AmpliTube presets section
    presetsHeaderLabel.setText("Presets originales de AmpliTube 5 (Solo lectura)", juce::dontSendNotification);
    presetsHeaderLabel.setFont(juce::FontOptions(15.5f, juce::Font::bold));
    presetsHeaderLabel.setColour(juce::Label::textColourId, colors::kCopper);
    addAndMakeVisible(presetsHeaderLabel);

    presetsInfoBanner.setText(
        juce::String::fromUTF8("AmpliTube 5 expone 0 programas VST3. Tus presets originales nunca se modifican. "
                               "Para importar uno: ábrelo en el editor nativo de AmpliTube (pestaña Rig) y pulsa "
                               "«Guardar sonido en OmniTube»."),
        juce::dontSendNotification);
    presetsInfoBanner.setFont(juce::FontOptions(12.5f));
    presetsInfoBanner.setColour(juce::Label::textColourId, colors::kTextSecondary);
    addAndMakeVisible(presetsInfoBanner);

    presetSearchBox.setTextToShowWhenEmpty("Filtrar presets originales por nombre o carpeta...",
                                           colors::kTextSecondary);
    presetSearchBox.onTextChange = [this] { applyPresetFilter(); };
    addAndMakeVisible(presetSearchBox);

    refreshPresetsButton.setButtonText("Refrescar");
    refreshPresetsButton.onClick = [this] { refreshPresets(currentPresetsDir); };
    addAndMakeVisible(refreshPresetsButton);

    choosePresetsFolderButton.setButtonText("Elegir carpeta...");
    choosePresetsFolderButton.onClick = [this] { handleChoosePresetsFolder(); };
    addAndMakeVisible(choosePresetsFolderButton);

    openPresetsExplorerButton.setButtonText("Abrir en Explorer");
    openPresetsExplorerButton.onClick = [this]
    {
        StandaloneLauncher::revealDirectoryInExplorer(currentPresetsDir);
    };
    addAndMakeVisible(openPresetsExplorerButton);

    backupPresetsButton.setButtonText("Copia de seguridad local");
    backupPresetsButton.onClick = [this] { handleBackupPresets(); };
    addAndMakeVisible(backupPresetsButton);

    presetsListBox.setModel(&presetsModel);
    presetsListBox.setRowHeight(24);
    presetsListBox.setColour(juce::ListBox::backgroundColourId, colors::kPanel);
    presetsListBox.setColour(juce::ListBox::outlineColourId, colors::kPanelBorder);
    presetsListBox.setOutlineThickness(1);
    addAndMakeVisible(presetsListBox);
}

void MySoundsComponent::ensureLoaded()
{
    if (initialDataLoaded)
        return;

    initialDataLoaded = true;
    refreshScenes();
    refreshPresets(currentPresetsDir);
}

void MySoundsComponent::refreshScenes()
{
    allScenes = sceneManager.listScenes();
    applySceneFilter();
}

void MySoundsComponent::refreshPresets(const juce::File& presetsDir)
{
    currentPresetsDir = presetsDir;
    allPresets = AmpliTubeLocator::scanPresetsReadOnly(currentPresetsDir);
    applyPresetFilter();
}

void MySoundsComponent::applySceneFilter()
{
    filteredScenes = sceneManager.filterScenes(allScenes,
                                               sceneSearchBox.getText(),
                                               categoryFilterBox.getText(),
                                               favoritesOnlyToggle.getToggleState());
    scenesListBox.updateContent();
    updateActionButtons();
}

void MySoundsComponent::applyPresetFilter()
{
    filteredPresets.clear();
    const auto q = presetSearchBox.getText().trim();
    for (const auto& p : allPresets)
    {
        if (q.isEmpty() || p.displayName.containsIgnoreCase(q) || p.relativeFolder.containsIgnoreCase(q))
            filteredPresets.push_back(p);
    }
    presetsListBox.updateContent();
    openPresetsExplorerButton.setEnabled(currentPresetsDir.isDirectory());
    backupPresetsButton.setEnabled(currentPresetsDir.isDirectory() && !allPresets.empty());
}

void MySoundsComponent::updateActionButtons()
{
    const int row = scenesListBox.getSelectedRow();
    const bool hasSelection = (row >= 0 && row < static_cast<int>(filteredScenes.size()));

    loadSceneButton.setEnabled(hasSelection);
    favoriteButton.setEnabled(hasSelection);
    duplicateButton.setEnabled(hasSelection);
    exportButton.setEnabled(hasSelection);
    deleteButton.setEnabled(hasSelection);

    if (hasSelection)
    {
        const auto& s = filteredScenes[static_cast<size_t>(row)];
        juce::String detail;
        detail << "Escena: " << s.name
               << " | SHA-256: " << s.sha256Hex.substring(0, 12) << "...";
        if (s.tags.size() > 0)
            detail << " | Etiquetas: " << s.tags.joinIntoString(", ");
        if (s.notes.isNotEmpty())
            detail << " | Notas: " << s.notes;
        statusLabel.setText(detail, juce::dontSendNotification);
    }
    else
    {
        statusLabel.setText(
            "Escenas: " + juce::String(static_cast<int>(allScenes.size()))
            + " | Presets originales detectados (solo lectura): "
            + juce::String(static_cast<int>(allPresets.size())),
            juce::dontSendNotification);
    }
}

void MySoundsComponent::handleLoadSelectedScene()
{
    const int row = scenesListBox.getSelectedRow();
    if (row < 0 || row >= static_cast<int>(filteredScenes.size()))
        return;

    if (onLoadSceneRequested)
        onLoadSceneRequested(filteredScenes[static_cast<size_t>(row)].sceneId);
}

void MySoundsComponent::handleToggleFavorite()
{
    const int row = scenesListBox.getSelectedRow();
    if (row < 0 || row >= static_cast<int>(filteredScenes.size()))
        return;

    juce::String err;
    if (!sceneManager.toggleFavorite(filteredScenes[static_cast<size_t>(row)].sceneId, err))
        statusLabel.setText("Error: " + err, juce::dontSendNotification);
    refreshScenes();
}

void MySoundsComponent::handleDuplicateScene()
{
    const int row = scenesListBox.getSelectedRow();
    if (row < 0 || row >= static_cast<int>(filteredScenes.size()))
        return;

    const auto& src = filteredScenes[static_cast<size_t>(row)];
    juce::String newId;
    juce::String err;
    if (sceneManager.duplicateScene(src.sceneId, src.name + " (Copia)", newId, err))
    {
        refreshScenes();
        statusLabel.setText("Escena duplicada correctamente.", juce::dontSendNotification);
    }
    else
    {
        statusLabel.setText("Error al duplicar: " + err, juce::dontSendNotification);
    }
}

void MySoundsComponent::handleExportScene()
{
    const int row = scenesListBox.getSelectedRow();
    if (row < 0 || row >= static_cast<int>(filteredScenes.size()))
        return;

    const auto sceneId = filteredScenes[static_cast<size_t>(row)].sceneId;
    const auto suggestedName = filteredScenes[static_cast<size_t>(row)].name.retainCharacters(
        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_ ") + ".omniscene.json";

    activeFileChooser = std::make_unique<juce::FileChooser>(
        "Exportar escena de OmniTube 5",
        appPaths.getUserDataRoot().getChildFile(suggestedName),
        "*.omniscene.json");

    activeFileChooser->launchAsync(
        juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
        [this, sceneId](const juce::FileChooser& chooser)
        {
            const auto target = chooser.getResult();
            if (target == juce::File())
                return;

            juce::String err;
            if (sceneManager.exportSceneBundle(sceneId, target, err))
                statusLabel.setText("Escena exportada a: " + target.getFullPathName(), juce::dontSendNotification);
            else
                statusLabel.setText("Error al exportar: " + err, juce::dontSendNotification);
        });
}

void MySoundsComponent::handleImportScene()
{
    activeFileChooser = std::make_unique<juce::FileChooser>(
        "Importar escena de OmniTube 5",
        appPaths.getUserDataRoot(),
        "*.omniscene.json");

    activeFileChooser->launchAsync(
        juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [this](const juce::FileChooser& chooser)
        {
            const auto source = chooser.getResult();
            if (source == juce::File())
                return;

            juce::String importedId;
            juce::String err;
            if (sceneManager.importSceneBundle(source, importedId, err))
            {
                refreshScenes();
                statusLabel.setText("Escena importada con integridad SHA-256 verificada.", juce::dontSendNotification);
            }
            else
            {
                statusLabel.setText("Error al importar: " + err, juce::dontSendNotification);
            }
        });
}

void MySoundsComponent::handleDeleteScene()
{
    const int row = scenesListBox.getSelectedRow();
    if (row < 0 || row >= static_cast<int>(filteredScenes.size()))
        return;

    juce::String err;
    if (sceneManager.deleteScene(filteredScenes[static_cast<size_t>(row)].sceneId, err))
    {
        refreshScenes();
        statusLabel.setText("Escena de OmniTube eliminada (presets originales de AmpliTube intactos).",
                            juce::dontSendNotification);
    }
    else
    {
        statusLabel.setText("Error al eliminar: " + err, juce::dontSendNotification);
    }
}

void MySoundsComponent::handleChoosePresetsFolder()
{
    activeFileChooser = std::make_unique<juce::FileChooser>(
        "Seleccionar carpeta de presets de AmpliTube 5 (solo lectura)",
        currentPresetsDir.isDirectory() ? currentPresetsDir : AppPaths::getDocumentsDirectory());

    activeFileChooser->launchAsync(
        juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
        [this](const juce::FileChooser& chooser)
        {
            const auto dir = chooser.getResult();
            if (!dir.isDirectory())
                return;

            refreshPresets(dir);
            if (onPresetsFolderChanged)
                onPresetsFolderChanged(dir);
            statusLabel.setText("Carpeta de presets actualizada (solo lectura): " + dir.getFullPathName(),
                                juce::dontSendNotification);
        });
}

void MySoundsComponent::handleBackupPresets()
{
    PresetBackupReport report;
    juce::String err;
    if (PresetBackup::createBackup(currentPresetsDir, appPaths.getBackupsDir(), report, err))
    {
        statusLabel.setText(
            "Copia de seguridad creada (" + juce::String(report.copiedFileCount) + " archivos copiados, "
            + juce::String(report.skippedCloudCount) + " solo-nube omitidos) en: "
            + report.backupDirectory.getFullPathName(),
            juce::dontSendNotification);
    }
    else
    {
        statusLabel.setText("Error en copia de seguridad: " + err, juce::dontSendNotification);
    }
}

void MySoundsComponent::paint(juce::Graphics& g)
{
    g.fillAll(colors::kBackground);
}

void MySoundsComponent::resized()
{
    auto bounds = getLocalBounds().reduced(12);

    // Top half: OmniTube Scenes
    scenesHeaderLabel.setBounds(bounds.removeFromTop(24));
    bounds.removeFromTop(4);

    auto filterRow = bounds.removeFromTop(28);
    favoritesOnlyToggle.setBounds(filterRow.removeFromRight(130));
    filterRow.removeFromRight(8);
    categoryFilterBox.setBounds(filterRow.removeFromRight(155));
    filterRow.removeFromRight(8);
    sceneSearchBox.setBounds(filterRow);

    bounds.removeFromTop(6);
    const int scenesListHeight = juce::jmax(110, (bounds.getHeight() - 165) / 2);
    scenesListBox.setBounds(bounds.removeFromTop(scenesListHeight));

    bounds.removeFromTop(6);
    auto actionRow = bounds.removeFromTop(30);
    loadSceneButton.setBounds(actionRow.removeFromLeft(130));
    actionRow.removeFromLeft(6);
    favoriteButton.setBounds(actionRow.removeFromLeft(90));
    actionRow.removeFromLeft(6);
    duplicateButton.setBounds(actionRow.removeFromLeft(90));
    actionRow.removeFromLeft(6);
    exportButton.setBounds(actionRow.removeFromLeft(95));
    actionRow.removeFromLeft(6);
    importButton.setBounds(actionRow.removeFromLeft(95));
    actionRow.removeFromLeft(6);
    deleteButton.setBounds(actionRow.removeFromLeft(90));

    bounds.removeFromTop(4);
    statusLabel.setBounds(bounds.removeFromTop(22));

    // Bottom half: Read-only AmpliTube Presets
    bounds.removeFromTop(8);
    presetsHeaderLabel.setBounds(bounds.removeFromTop(22));
    presetsInfoBanner.setBounds(bounds.removeFromTop(34));

    auto presetBar = bounds.removeFromTop(28);
    backupPresetsButton.setBounds(presetBar.removeFromRight(175));
    presetBar.removeFromRight(6);
    openPresetsExplorerButton.setBounds(presetBar.removeFromRight(130));
    presetBar.removeFromRight(6);
    choosePresetsFolderButton.setBounds(presetBar.removeFromRight(125));
    presetBar.removeFromRight(6);
    refreshPresetsButton.setBounds(presetBar.removeFromRight(85));
    presetBar.removeFromRight(8);
    presetSearchBox.setBounds(presetBar);

    bounds.removeFromTop(6);
    presetsListBox.setBounds(bounds);
}
} // namespace omnitube::ui
