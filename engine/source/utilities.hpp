#pragma once

#include <string>
#include <vector>
#include <chrono>
#include <cstdint>
#include <ctime>
#include <filesystem>
#include <algorithm>
#include <optional>
#include <type_traits>
#include "imgui.h"

namespace NDT
{
	/// @brief Знак "(?)" с всплывающей подсказкой при наведении
	/// @param desc Текст подсказки
	void HelpMarker(const char *desc);
	/// @brief Открыть паспорт аппарата из папки manual рядом с исполняемым файлом.
	void ManualLink(const char *label, const char *filename);

	/// @brief Получить текущую локальную дату в формате ISO 8601 (YYYY-MM-DD) - для хранения в БД
	/// @return std::string в формате ISO 8601 (YYYY-MM-DD)
	std::string GetCurrentIsoDate();

	/// @brief Разобрать дату в формате ISO 8601 (YYYY-MM-DD);
	/// @brief при ошибке разбора возвращает 1900-01-01
	/// @return std::tm
	tm ParseIsoDateTm(const std::string &isoDate);

	/// @brief Преобразовать дату tm в формат ISO 8601 (YYYY-MM-DD) - для хранения в БД
	/// @return std::string в формате ISO 8601 (YYYY-MM-DD)
	std::string FormatIsoDateTm(const tm &dateTm);

	/// @brief Преобразовать ISO-дату в формат ДД.ММ.ГГГГ - для отображения в UI
	/// @return std::string в формате ДД.ММ.ГГГГ
	std::string FormatDateForDisplay(const std::string &isoDate);

	std::chrono::year_month_day GetTerm(const std::chrono::year_month_day &date1,
										const std::chrono::year_month_day &date2 = std::chrono::floor<std::chrono::days>(std::chrono::system_clock::now()));

	/// @brief Разобрать дату в формате ISO 8601 (YYYY-MM-DD) в std::chrono::year_month_day
	std::chrono::year_month_day ParseIsoDate(const std::string &isoDate);

	/// @brief Отформатировать разницу дат (результат GetTerm) в строку вида "5 лет 3 месяца 12 дней"
	std::string FormatTerm(const std::chrono::year_month_day &term);

	/// @brief Стаж на сегодняшний день, вычисляется как разница между текущей датой и датой трудоустройства
	std::string GetExperience(const std::string &isoDate);

	/// @brief Вычисление количества участков по 300 мм
	/// @param diam диаметр свариваемых труб
	/// @return Количество участков
	std::vector<std::string> CalculateNumString(int diam, int range = 300);

	/// @brief Максимально допустимая плотность снимка, в зависимости от яркости негатоскопа
	/// @param negBright паспортная яркость негатоскопа
	/// @return Плотность снимка в е.о.п.
	float GetMetalDensity(int negBright);

	/// @brief Сгенерировать UUID v7 (первые 48 бит - unix-время в мс, остальное - случайность)
	std::string GenerateUuidV7();

	/// @brief Общая часть всех сохраняемых в БД записей: идентификатор, отметка последнего
	/// изменения и момент мягкого удаления.
	/// Наследование здесь - переиспользование данных, а не полиморфизм: виртуальных функций нет,
	/// хранить и удалять записи через указатель на базу никто не будет
	struct DbRecord
	{
		std::string id = GenerateUuidV7(); ///< UUID v7, генерируется на клиенте при создании записи
		std::chrono::sys_seconds updatedAt =
			std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now()); ///< когда запись последний раз менялась
		std::optional<std::chrono::sys_seconds> deletedAt;							   ///< nullopt = не удалена; иначе - момент "мягкого" удаления
	};

	/// @brief Отметить запись изменённой. База перезаписывает только записи с updatedAt
	/// не раньше прошлого сохранения - правка без этой отметки не сохранится
	inline void MarkUpdated(DbRecord &record)
	{
		record.updatedAt = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
	}

	/// @brief Мягко удалить запись. Удаление - тоже изменение: без отметки updatedAt
	/// запись с проставленным deletedAt не попала бы в базу
	inline void MarkDeleted(DbRecord &record)
	{
		MarkUpdated(record);
		record.deletedAt = record.updatedAt;
	}

	/// @brief Сбросить fileData во временный файл с именем fileName и открыть его
	/// ассоциированным приложением ОС (через ImGui::GetPlatformIO().Platform_OpenInShellFn -
	/// ShellExecuteW на Windows, system("open ...")/xdg-open на macOS/Linux)
	void OpenFileFromBytes(const std::string &fileName, const std::vector<std::uint8_t> &fileData);

	/// @brief Файл, прикреплённый к записи (свидетельство о поверке, техкарта, документ).
	/// В базе лежит в отдельной таблице files, запись хранит только его id. Содержимое под одним
	/// id никогда не меняется: другой файл получает новый id - так файл уходит на сервер один раз,
	/// а правка самой записи не тащит за собой мегабайты
	struct AttachedFile
	{
		std::string id;					///< пусто - файл не прикреплён
		std::string name;				///< исходное имя с расширением - по нему ОС выбирает, чем открыть
		std::vector<std::uint8_t> data; ///< содержимое целиком

		bool IsEmpty() const { return id.empty(); }

		/// @brief Прочитать файл с диска под новым id
		/// @return false - файл не открылся, прежнее содержимое не тронуто
		bool LoadFromDisk(const std::filesystem::path &path);

		/// @brief Открыть приложением ОС (через временную копию - см. OpenFileFromBytes)
		void Open() const { OpenFileFromBytes(name, data); }

		void Clear();
	};

	/// @brief Построить std::filesystem::path из UTF-8 строки в обход текущей кодовой страницы ОС
	/// (обычный конструктор path(std::string)/path::string() на Windows трактует байты через ANSI-
	/// кодовую страницу процесса - кириллица в имени файла ломается, если она не совпадает с CP1251)
	std::filesystem::path PathFromUtf8(const std::string &utf8);

	/// @brief Получить путь в виде UTF-8 std::string в обход текущей кодовой страницы ОС
	std::string PathToUtf8(const std::filesystem::path &path);

	/// @brief Привести UTF-8 строку к нижнему регистру (ASCII + кириллица) - для поиска без учёта регистра
	std::string ToLowerUtf8(const std::string &s);

	/// @brief Сделать строку пригодной для имени файла: символы, запрещённые в именах Windows
	/// (\ / : * ? " < > |), заменяются на "-". Номер заключения вида "Ф1/К1-РК" иначе превращается
	/// в путь с несуществующей папкой
	std::string MakeSafeFileName(std::string name);

	/// @brief Рисует однострочный текст ячейки таблицы; если он не влезает по ширине столбца - при наведении
	/// показывает тултип с полным содержимым (по аналогии с тем, как ImGui сам подсказывает обрезанные заголовки таблицы)
	void TextWithTooltipIfTruncated(const std::string &text);

	/// @brief Комбобокс со значениями перечисления, одиночный выбор
	/// @param value текущее значение, меняется при выборе
	/// @param getName функция получения строки по значению (GetCategoryStr, GetWeldJointTypeStr...)
	/// @return true, если значение изменилось
	template <typename E, typename GetName>
	bool EnumCombo(const char *label, E &value, GetName getName)
	{
		static_assert(std::is_enum_v<E>, "EnumCombo работает только с перечислениями, оканчивающимися маркером Count");

		bool changed = false;
		if (ImGui::BeginCombo(label, getName(value).c_str()))
		{
			for (int i = 0; i < static_cast<int>(E::Count); ++i)
			{
				const auto item = static_cast<E>(i);

				const bool isSelected = (value == item);
				if (ImGui::Selectable(getName(item).c_str(), isSelected))
				{
					value = item;
					changed = true;
				}

				if (isSelected)
					ImGui::SetItemDefaultFocus();
			}
			ImGui::EndCombo();
		}
		return changed;
	}

	/// @brief Комбобокс с чекбоксами, множественный выбор
	/// @param preview строка в свёрнутом комбобоксе - собирается вызывающим (GetWeldingMethodsStr)
	/// @param values отмеченные значения, хранятся по порядку перечисления
	/// @param getName функция получения строки по значению
	/// @param getTooltip расшифровка значения, показывается при наведении
	/// @return true, если набор изменился
	template <typename E, typename GetName, typename GetTooltip>
	bool EnumCheckboxCombo(const char *label, const char *preview, std::vector<E> &values, GetName getName, GetTooltip getTooltip)
	{
		static_assert(std::is_enum_v<E>, "EnumCheckboxCombo работает только с перечислениями, оканчивающимися маркером Count");

		bool changed = false;
		if (ImGui::BeginCombo(label, preview))
		{
			for (int i = 0; i < static_cast<int>(E::Count); ++i)
			{
				const auto item = static_cast<E>(i);

				ImGui::PushID(i);

				bool isSelected = std::ranges::find(values, item) != values.end();
				if (ImGui::Checkbox(getName(item).c_str(), &isSelected))
				{
					if (isSelected)
						/// вставляем по порядку перечисления - собранная строка не должна зависеть от порядка кликов
						values.insert(std::ranges::upper_bound(values, item), item);
					else
						std::erase(values, item);

					changed = true;
				}

				ImGui::SetItemTooltip("%s", getTooltip(item).c_str());

				ImGui::PopID();
			}
			ImGui::EndCombo();
		}
		return changed;
	}
}
