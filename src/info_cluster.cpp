#include "../include/info_cluster.h"

#include "../include/engine_sim_application.h"

#include <sstream>
#include <iomanip>

InfoCluster::InfoCluster() {
    m_engine = nullptr;
    m_loadEngineButton = nullptr;
    m_reloadButton = nullptr;
    m_loadThemeButton = nullptr;
    m_exitButton = nullptr;
    m_logMessage = "Started";
}

InfoCluster::~InfoCluster() {
    /* void */
}

void InfoCluster::initialize(EngineSimApplication *app) {
    UiElement::initialize(app);

    m_loadEngineButton = addElement<UiButton>(this);
    m_reloadButton = addElement<UiButton>(this);
    m_loadThemeButton = addElement<UiButton>(this);
    m_exitButton = addElement<UiButton>(this);

    m_loadEngineButton->m_text = "LOAD ENGINE";
    m_reloadButton->m_text = "RELOAD";
    m_loadThemeButton->m_text = "LOAD THEME";
    m_exitButton->m_text = "EXIT";

    for (UiButton *button : { m_loadEngineButton, m_reloadButton, m_loadThemeButton, m_exitButton }) {
        button->m_fontSize = 14.0f;
        button->setLocalPosition({ 0, 0 });
    }
}

void InfoCluster::signal(UiElement *element, Event event) {
    if (event != Event::Clicked) return;

    // The actual work happens in the main loop: loading a script rebuilds
    // the user interface, which would delete this element while it runs.
    if (element == m_loadEngineButton) {
        m_app->requestUiAction(EngineSimApplication::UiAction::LoadEngine);
    }
    else if (element == m_reloadButton) {
        m_app->requestUiAction(EngineSimApplication::UiAction::Reload);
    }
    else if (element == m_loadThemeButton) {
        m_app->requestUiAction(EngineSimApplication::UiAction::LoadTheme);
    }
    else if (element == m_exitButton) {
        m_app->requestUiAction(EngineSimApplication::UiAction::Exit);
    }
}

void InfoCluster::layout() {
    Grid grid;
    grid.h_cells = 6;
    grid.v_cells = 4;

    const Bounds titleBounds = grid.get(m_bounds, 1, 0, 5, 2);

    Grid titleRows;
    titleRows.h_cells = 1;
    titleRows.v_cells = 8;
    const Bounds buttonRow = titleRows.get(titleBounds, 0, 5, 1, 3).inset(8.0f);

    Grid buttons;
    buttons.h_cells = 4;
    buttons.v_cells = 1;

    UiButton *list[] = { m_loadEngineButton, m_reloadButton, m_loadThemeButton, m_exitButton };
    for (int i = 0; i < 4; ++i) {
        if (list[i] == nullptr) continue;
        list[i]->m_bounds = buttons.get(buttonRow, i, 0).inset(4.0f);
        list[i]->setLocalPosition({ 0, 0 });
    }
}

void InfoCluster::destroy() {
    UiElement::destroy();
}

void InfoCluster::update(float dt) {
    layout();
    UiElement::update(dt);
}

void InfoCluster::render() {
    Grid grid;
    grid.h_cells = 6;
    grid.v_cells = 4;

    const Bounds logoBounds = grid.get(m_bounds, 0, 0, 1, 2);
    drawFrame(logoBounds, 1.0f, m_app->getForegroundColor(), m_app->getBackgroundColor());

    drawModel(
        m_app->getAssetManager()->GetModelAsset("Logo"),
        m_app->getForegroundColor(),
        logoBounds.getPosition(Bounds::center),
        Point(logoBounds.height(), logoBounds.height()) * 0.75f);

    const Bounds titleBounds = grid.get(m_bounds, 1, 0, 5, 2);
    drawFrame(titleBounds, 1.0f, m_app->getForegroundColor(), m_app->getBackgroundColor());

    Grid titleRows;
    titleRows.h_cells = 1;
    titleRows.v_cells = 8;
    drawAlignedText(
        "ENGINE SIMULATOR",
        titleRows.get(titleBounds, 0, 0, 1, 2).inset(10.0f),
        34.0f,
        Bounds::lm,
        Bounds::lm);
    drawAlignedText(
        "YOUTUBE/ANGETHEGREAT  +  TURBO MOD",
        titleRows.get(titleBounds, 0, 2, 1, 2).inset(10.0f),
        18.0f,
        Bounds::lm,
        Bounds::lm);
    drawAlignedText(
        "BUILD: v" + EngineSimApplication::getBuildVersion() + " // " __DATE__,
        titleRows.get(titleBounds, 0, 4).inset(10.0f),
        13.0f,
        Bounds::lm,
        Bounds::lm);

    const Bounds engineInfoBounds = grid.get(m_bounds, 0, 2, 6, 1);
    drawFrame(engineInfoBounds, 1.0f, m_app->getForegroundColor(), m_app->getBackgroundColor());

    drawAlignedText(
        (m_engine != nullptr) ? m_engine->getName() : "<NO ENGINE>",
        engineInfoBounds.inset(10.0f),
        24.0f,
        Bounds::lm,
        Bounds::lm);

    std::stringstream ss;
    if (m_engine != nullptr) {
        ss << std::fixed;

        if (m_engine->getDisplacement() < units::volume(1.0, units::L)) {
            ss << std::setprecision(0) << units::convert(m_engine->getDisplacement(), units::cc) << " cc -- ";
        }
        else {
            ss << std::setprecision(1) << units::convert(m_engine->getDisplacement(), units::L) << " L -- ";
        }

        ss << std::setprecision(0) << units::convert(m_engine->getDisplacement(), units::cubic_inches) << " CI";
    }
    else {
        ss << "N/A";
    }

    drawAlignedText(
        ss.str(),
        engineInfoBounds.inset(10.0f),
        24.0f,
        Bounds::rm,
        Bounds::rm);

    const Bounds infoMessagesBounds = grid.get(m_bounds, 0, 3, 6, 1);
    drawFrame(infoMessagesBounds, 1.0f, m_app->getForegroundColor(), m_app->getBackgroundColor());

    drawAlignedText(
        m_logMessage,
        infoMessagesBounds.inset(10.0f),
        24.0f,
        Bounds::lm,
        Bounds::lm);

    layout();
    UiElement::render();
}
