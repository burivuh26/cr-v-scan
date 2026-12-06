# Источники

| Проект | Что взяли | Лицензия |
|---|---|---|
| [kerpz/ArduinoHondaOBD](https://github.com/kerpz/ArduinoHondaOBD) | формат кадров, адреса, формулы (обороты, температура, MAP, TPS и др.) | не указана |
| [fedelt01hub/honda-civic-scanner](https://github.com/fedelt01hub/honda-civic-scanner) | ESP32 + L9637D, обработка эха, расширенная карта блоков 0x00–0x30, бит CEL | не указана |
| [Pedrosin/hondash-br](https://github.com/Pedrosin/hondash-br) | идея эмулятора ЭБУ для разработки без машины (их эмулятор написан под протокол Keihin на 10400 бод, нам не подходит как есть) | не указана |
| [AutotronicCommunity/Honda_Keihin_KLine_Protocol](https://github.com/AutotronicCommunity/Honda_Keihin_KLine_Protocol) | **не наш протокол**: Keihin на 10400 бод для мотоциклов Honda, упоминаем, чтобы не путать | не указана |
| [pablobuenaposada/HonDash](https://github.com/pablobuenaposada/HonDash) | **не подходит**: нужен блок Hondata K-Pro/S300, к DLC не подключается | есть |

## Правило

У справочных проектов нет лицензии, поэтому по умолчанию на их код распространяются все права авторов.
**Код из них не копируем.** Протокол (форматы кадров, адреса, формулы) — это факты:
описываем их своими словами и реализуем заново, указывая источник.
