#pragma once
// ============================================================================
//  SafeInt — число, которое не хранится в памяти открытым текстом.
//
//  Внутри два int:
//    m_key  — случайное число (генерируется при создании объекта);
//    m_data — значение, закодированное как value ^ m_key.
//
//  При присваивании новое число ксорится с ключом и кладётся в m_data.
//  При чтении m_data ксорится с ключом обратно. Снаружи тип ведёт себя как
//  обычный int: сравнения, арифметика и передача в функции с параметром int
//  работают через operator int.
//
//  Это не криптография, а обфускация: она мешает найти и поправить число
//  в памяти отладчиком/редактором (Cheat Engine, DevTools Memory,
//  emscripten getValue / heap) и при этом не ломает игровую логику.
//
//  Важные свойства:
//   * Ключ НЕ хранится отдельно от значения в «читаемом» виде — он лежит
//     в том же объекте, но каждый объект получает свой случайный ключ,
//     поэтому сканирование памяти не даёт ни значения, ни ключа целиком.
//   * Копирование перекодирует значение под новый случайный ключ —
//     даже если в памяти осталась копия, ключ у неё другой.
//   * Ключ не должен быть 0 (иначе m_data == value открытым текстом).
//
//  Чего SafeInt НЕ делает (осознанно):
//   * не мешает find-scan «значение изменилось» (Cheat Engine на 4 байта):
//     значение меняется на каждом кадре, найти адрес по изменению можно.
//     От этого спасает только «зеркальное» поле с задержкой (см. HISTORY)
//     или хранение значения в зашифрованном виде, меняющемся каждый кадр.
//   * не защищает от чтения исходников/отладки wasm.
// ============================================================================
#include <random>

namespace fox {

class SafeInt {
public:
    SafeInt() : m_key(RandomKey()), m_data(m_key) {}   // 0 ^ key == key
    SafeInt(int value) : m_key(RandomKey()), m_data(value ^ m_key) {}

    // Копирование перекодирует значение под собственный случайный ключ.
    SafeInt(const SafeInt& other) : m_key(RandomKey()), m_data(other.Get() ^ m_key) {}
    SafeInt& operator=(const SafeInt& other) { m_data = other.Get() ^ m_key; return *this; }

    SafeInt& operator=(int value) { m_data = value ^ m_key; return *this; }

    // Чтение: обратное XOR.
    operator int() const { return m_data ^ m_key; }
    int Get() const        { return m_data ^ m_key; }

    // Присваивания и инкременты — чтобы работали привычные записи.
    SafeInt& operator+=(int v) { return *this = Get() + v; }
    SafeInt& operator-=(int v) { return *this = Get() - v; }
    SafeInt& operator++()      { return *this = Get() + 1; }
    SafeInt  operator++(int)   { SafeInt old(*this); *this = Get() + 1; return old; }
    SafeInt& operator--()      { return *this = Get() - 1; }
    SafeInt  operator--(int)   { SafeInt old(*this); *this = Get() - 1; return old; }

private:
    // Случайный 31-битный ключ. 0 исключён: значение без изменения не
    // должно выглядеть открытым текстом (m_data == value ^ 0 == value).
    // mt19937 и random_device есть и в Emscripten (рантайм-энтропия
    // берётся из браузера), так что на вебе ключ тоже случайный.
    static int RandomKey() {
        static thread_local std::mt19937 rng{std::random_device{}()};
        std::uniform_int_distribution<int> dist(1, 0x7fffffff);
        return dist(rng);
    }

    int m_key  = 1;   // случайный ключ (никогда не 0)
    int m_data = 0;   // значение ^ ключ
};

} // namespace fox
