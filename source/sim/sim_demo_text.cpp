// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "sim/sim_demo_text.hpp"

namespace sim_demo_text
{
namespace
{
struct Words
{
    std::string_view lang, motd, declined, maintenance;
};

constexpr Words WORDS[] = {
    { "en-US", "Welcome to Pulka's demo shelf: made-up games, installed on a simulated console.",
      "We do not own this game, so it is not on the shelf. Ask again if that changes.",
      "A larger disk goes in tonight. The games stay where they are." },
    { "de", "Willkommen im Demo-Regal von Pulka: erfundene Spiele, installiert auf einer simulierten Konsole.",
      "Dieses Spiel besitzen wir nicht, daher steht es nicht im Regal. Fragen Sie wieder, falls sich das ändert.",
      "Heute Abend kommt eine größere Festplatte hinein. Die Spiele bleiben, wo sie sind." },
    { "es", "Bienvenido a la estantería de demostración de Pulka: juegos inventados, instalados en una consola simulada.",
      "No tenemos este juego, así que no está en la estantería. Vuelve a pedirlo si eso cambia.",
      "Esta noche ponemos un disco más grande. Los juegos siguen en su sitio." },
    { "fr", "Bienvenue sur l’étagère de démonstration de Pulka : des jeux inventés, installés sur une console simulée.",
      "Nous ne possédons pas ce jeu, il n’est donc pas sur l’étagère. Redemandez-le si cela change.",
      "On installe un disque plus grand ce soir. Les jeux restent à leur place." },
    { "it", "Benvenuto nello scaffale dimostrativo di Pulka: giochi inventati, installati su una console simulata.",
      "Non possediamo questo gioco, quindi non è sullo scaffale. Richiedilo di nuovo se le cose cambiano.",
      "Stasera montiamo un disco più grande. I giochi restano al loro posto." },
    { "ja", "Pulka のデモ用の棚へようこそ。架空のゲームを、シミュレートした本体にインストールします。",
      "このゲームは持っていないため、棚にはありません。状況が変わったら、もう一度リクエストしてください。",
      "今夜、より大きなディスクに交換します。ゲームはそのまま残ります。" },
    { "ko", "Pulka 데모 선반에 오신 것을 환영합니다. 가상의 게임을 시뮬레이션 본체에 설치합니다.",
      "이 게임은 보유하고 있지 않아 선반에 없습니다. 상황이 바뀌면 다시 요청해 주세요.",
      "오늘 밤 더 큰 디스크로 교체합니다. 게임은 그대로 있습니다." },
    { "nl", "Welkom bij de demoplank van Pulka: verzonnen games, geïnstalleerd op een gesimuleerde console.",
      "Deze game hebben we niet, dus hij staat niet op de plank. Vraag hem opnieuw aan als dat verandert.",
      "Vanavond komt er een grotere schijf in. De games blijven waar ze zijn." },
    { "pt", "Bem-vindo à prateleira de demonstração do Pulka: jogos inventados, instalados numa consola simulada.",
      "Não temos este jogo, por isso não está na prateleira. Volta a pedi-lo se isso mudar.",
      "Esta noite pomos um disco maior. Os jogos ficam onde estão." },
    { "pt-BR", "Boas-vindas à estante de demonstração do Pulka: jogos inventados, instalados em um console simulado.",
      "Não temos este jogo, por isso ele não está na estante. Peça de novo se isso mudar.",
      "Hoje à noite vamos colocar um disco maior. Os jogos continuam onde estão." },
    { "ru", "Добро пожаловать на демонстрационную полку Pulka: выдуманные игры, установленные на симулированную консоль.",
      "У нас нет этой игры, поэтому её нет на полке. Запросите снова, если это изменится.",
      "Сегодня вечером ставим диск побольше. Игры останутся на месте." },
    { "zh-Hans", "欢迎来到 Pulka 的演示书架：虚构的游戏，安装到模拟的主机上。",
      "我们没有这款游戏，所以书架上没有。如果情况有变，请再次申请。",
      "今晚更换更大的硬盘，游戏都会保留。" },
    { "zh-Hant", "歡迎來到 Pulka 的示範書架：虛構的遊戲，安裝到模擬的主機上。",
      "我們沒有這款遊戲，所以書架上沒有。如果情況有變，請再次提出請求。",
      "今晚更換更大的硬碟，遊戲都會保留。" },
};

const Words& words(std::string_view lang)
{
    for (const Words& w : WORDS)
        if (w.lang == lang) return w;
    const std::string_view base = lang.substr(0, lang.find('-'));
    for (const Words& w : WORDS)
        if (w.lang == base) return w;
    return WORDS[0];
}
}   // namespace

std::string motd(std::string_view lang) { return std::string(words(lang).motd); }
std::string maintenance(std::string_view lang) { return std::string(words(lang).maintenance); }
std::string declined_reason(std::string_view lang) { return std::string(words(lang).declined); }

}   // namespace sim_demo_text
