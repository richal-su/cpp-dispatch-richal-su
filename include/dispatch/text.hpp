/** @file
 * @brief Публичный интерфейс модуля text.
 */
#pragma once

#include <cstddef>
#include <string>
#include <string_view>

namespace dispatch {

/** @brief Подсчитывает символы UTF-8.
 * @param s Текст UTF-8.
 * @return Количество символов.
 */
std::size_t utf8_length(std::string_view s);
/** @brief Переводит поддерживаемые буквы в нижний регистр.
 * @param s Текст UTF-8.
 * @return Преобразованный текст.
 */
std::string utf8_lower(std::string_view s);
/** @brief Дополняет текст пробелами справа.
 * @param s Текст UTF-8.
 * @param width Ширина в символах.
 * @return Текст заданной минимальной ширины.
 */
std::string pad_right(std::string_view s, std::size_t width);
/** @brief Дополняет текст пробелами слева.
 * @param s Текст UTF-8.
 * @param width Ширина в символах.
 * @return Текст заданной минимальной ширины.
 */
std::string pad_left(std::string_view s, std::size_t width);

}  // namespace dispatch
