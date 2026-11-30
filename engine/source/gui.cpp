#include "gui.hpp"
#include <format>
#include <SDL3/SDL.h>
#include "implot.h"
#include "embeddedFonts.hpp"
#include "applicationData.hpp"
#include "resourceManager.hpp"

Gui::Gui(ApplicationData &coreAppData, ResourceManager &resourceManager, Laboratory &laboratory)
	: appData{coreAppData},
	  resManager{resourceManager},
	  lab{laboratory},
	  settingsWindow{appData},
	  labWindow{appData, resManager, lab}
{
}

void Gui::InitImGui()
{
	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	ImPlot::CreateContext();
	ImGuiIO &io = ImGui::GetIO();
	io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard; // Enable Keyboard Controls
	// io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;  // Enable Gamepad Controls
	io.IniFilename = appData.pathToImGuiIniFile;

	// Шрифты грузятся один раз под fontSizeMax - атлас в этой версии ImGui рендерит глифы под
	// итоговый масштабированный размер на лету (style.FontScaleMain/FontScaleDpi), пересборка
	// атласа при смене масштаба не нужна. Все доступные шрифты грузятся сразу, чтобы переключение
	// в настройках не требовало пересборки атласа.
	//appData.fontShareTechMonoRegular = LoadEmbeddedShareTechMono(io, appData.fontSizeMax);

	auto fonts = LoadEmbeddedImGuiFonts(io, appData.fontSizeMax);
	appData.fontNotoSansRegular = fonts.at(0);
	appData.fontNotoSansBold = fonts.at(1);
	appData.fontNotoSansItalic = fonts.at(2);
	appData.fontNotoSansBoldItalic = fonts.at(3);
	appData.fontShareTechMonoRegular = fonts.at(4);

	switch (appData.font)
	{
	case AppFont::ShareTechMonoRegular:
		io.FontDefault = appData.fontShareTechMonoRegular;
		break;
	case AppFont::NotoSansRegular:
		io.FontDefault = appData.fontNotoSansRegular;
		break;
	case AppFont::NotoSansBold:
		io.FontDefault = appData.fontNotoSansBold;
		break;
	case AppFont::NotoSansItalic:
		io.FontDefault = appData.fontNotoSansItalic;
		break;
	case AppFont::NotoSansBoldItalic:
		io.FontDefault = appData.fontNotoSansBoldItalic;
		break;
	case AppFont::Count:
		break;
	}

	switch (appData.style)
	{
	case GuiStyle::Dark:
		ImGui::StyleColorsDark();
		break;

	case GuiStyle::Light:
		ImGui::StyleColorsLight();
		break;

	case GuiStyle::Classic:
		ImGui::StyleColorsClassic();
		break;

	default:
		ImGui::StyleColorsDark();
		break;
	}

	ImGuiStyle &style = ImGui::GetStyle();
	style.WindowRounding = appData.windowRounding;
	style.FrameRounding = appData.frameRounding;
	style.GrabRounding = appData.grabRounding;
	style.WindowBorderSize = 0.0f;

	referenceStyle = style; // немасштабированный эталон - снят до применения масштаба

	ApplyScale();

	ImGui_ImplSDL3_InitForSDLRenderer(appData.window, appData.renderer);
	ImGui_ImplSDLRenderer3_Init(appData.renderer);

	SDL_Log("ImGui initialized successfully.");
}

void Gui::ApplyScale()
{
	ImGuiStyle &style = ImGui::GetStyle();
	style = referenceStyle; // сбрасываем отступы/rounding к эталону - ScaleAllSizes не идемпотентна
#ifdef WIN32
	// На Linux SDL_GetWindowDisplayScale даёт слишком крупные виджеты при ScaleAllSizes,
	// в отличие от Windows - поэтому отступы/rounding масштабируем только на Windows.
	style.ScaleAllSizes(appData.mainScale);
#endif

	style.FontScaleDpi = appData.mainScale;						// масштаб от DPI монитора
	style.FontScaleMain = appData.fontSize / appData.fontSizeMax; // ручная настройка размера шрифта
}

void Gui::ProcessEventImGui(const SDL_Event *event)
{
	ImGui_ImplSDL3_ProcessEvent(event);
}

// Добавить в начало SDL_AppIterate
void Gui::IterateImGui()
{
	ImGui_ImplSDLRenderer3_NewFrame();
	ImGui_ImplSDL3_NewFrame();
	ImGui::NewFrame();

	if (quitRequested)
	{
		quitRequested = false; // само состояние открытости попапа дальше держит ImGui, повторно OpenPopup звать не нужно
		ImGui::OpenPopup("Выход из приложения");
	}

	/// позиция задаётся каждый кадр (ImGuiCond_Always) - иначе после ресайза окна попап остаётся на старом месте
	ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
	if (ImGui::BeginPopupModal("Выход из приложения", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove))
	{
		ImGui::TextUnformatted("Завершить работу?");
		ImGui::Separator();

		if (ImGui::Button("Да", ImVec2(120, 0)))
		{
			quitConfirmed = true;
			ImGui::CloseCurrentPopup();
		}

		ImGui::SameLine();
		if (ImGui::Button("Нет", ImVec2(120, 0)))
			ImGui::CloseCurrentPopup();

		ImGui::SetItemDefaultFocus();
		ImGui::EndPopup();
	}

	//---------------------------------
	if (buttonsWindowOpen)
		ButtonsWindow();

	if (settingsWindowOpen)
		settingsWindow.Show(settingsWindowOpen);

	if (labWindowIsOpen)
		labWindow.Show(labWindowIsOpen);
	//---------------------------------

	// Для работы с HiDPI
	ImGuiIO &io = ImGui::GetIO();
	SDL_SetRenderScale(appData.renderer,
					   io.DisplayFramebufferScale.x,
					   io.DisplayFramebufferScale.y);

	static float fpsUpdateTimer = 0.0f;
	fpsUpdateTimer += io.DeltaTime;
	if (fpsUpdateTimer >= 0.5f)
	{
		SDL_SetWindowTitle(appData.window, std::format("NDT Lab - {:.0f} FPS", io.Framerate).c_str());
		fpsUpdateTimer = 0.0f;
	}
}

// Добавить перед SDL_RenderPresent
void Gui::RenderImGui()
{
	ImGui::Render();
	ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), appData.renderer);
}

void Gui::ButtonsWindow()
{
	ImGuiViewport *viewport = ImGui::GetMainViewport();
	ImGui::SetNextWindowPos(viewport->GetCenter());

	// Кнопки без окна
	ImGuiWindowFlags window_flags =
		ImGuiWindowFlags_NoDecoration |
		// ImGuiWindowFlags_NoMove |
		ImGuiWindowFlags_AlwaysAutoResize |
		ImGuiWindowFlags_NoSavedSettings |
		ImGuiWindowFlags_NoBringToFrontOnFocus |
		ImGuiWindowFlags_NoBackground;

	if (ImGui::Begin("Main Window", &buttonsWindowOpen, window_flags))
	{
		if (ImGui::Button("Настройки"))
			settingsWindowOpen = true;

		if (ImGui::Button("Вход в ЛНК"))
		{
			lab.LoadDB(); /// база читается при входе в ЛНК, а не при старте приложения
			labWindowIsOpen = true;
		}
	}
	ImGui::End();
}

Gui::~Gui()
{
	ImGui_ImplSDLRenderer3_Shutdown();
	ImGui_ImplSDL3_Shutdown();
	ImPlot::DestroyContext();
	ImGui::DestroyContext();
	SDL_Log("ImGui shutdown complete.");
}
