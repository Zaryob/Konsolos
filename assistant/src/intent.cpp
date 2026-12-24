#include "intent.h"

#include <QList>
#include <QLocale>
#include <QRegularExpression>
#include <QStringList>

namespace assistant {

namespace {

struct Entry
{
    const char *result;
    // Beginnings of words, so that Turkish endings do not matter: "kulaklı" is also
    // "kulaklığımı". A word that ends with "." has to match whole; "a b" is two words in a row.
    const char *words;
};

// Lower case, without the accents that are often left out on a small keyboard.
QString plain(const QString &text)
{
    QString out = QLocale(QLocale::Turkish).toLower(text);
    static const QList<std::pair<QChar, QChar>> letters{
        {QChar(0x131), u'i'}, {QChar(0x11f), u'g'}, {QChar(0xfc), u'u'}, {QChar(0x15f), u's'},
        {QChar(0xf6), u'o'}, {QChar(0xe7), u'c'}, {QChar(0xe2), u'a'}, {QChar(0xee), u'i'}};
    for (const auto &[from, to] : letters)
        out.replace(from, to);
    static const QRegularExpression other(QStringLiteral("[^a-z0-9]+"));
    return out.replace(other, QStringLiteral(" ")).trimmed();
}

// The entry whose words fit most often; the first of them if several fit equally.
template<std::size_t N>
QString bestOf(const Entry (&entries)[N], const QString &question)
{
    const QString text = QLatin1Char(' ') + plain(question) + QLatin1Char(' ');
    QString best;
    int most = 0;
    for (const Entry &entry : entries) {
        int count = 0;
        const QStringList words = QString::fromLatin1(entry.words).split(QLatin1Char(','));
        for (QString word : words) {
            if (word.endsWith(QLatin1Char('.')))
                word.back() = QLatin1Char(' ');
            if (text.contains(QLatin1Char(' ') + word))
                ++count;
        }
        if (count > most) {
            most = count;
            best = QString::fromLatin1(entry.result);
        }
    }
    return best;
}

} // namespace

bool mentions(const QString &question, const QString &name)
{
    const QString word = plain(name);
    return !word.isEmpty()
        && (QLatin1Char(' ') + plain(question) + QLatin1Char(' ')).contains(QLatin1Char(' ') + word + QLatin1Char(' '));
}

QString screenFor(const QString &question)
{
    static constexpr Entry screens[] = {
        {"quick", "kapat.,cihazi kapat,yeniden baslat,kilitle,ekrani kapat,oturumu kapat,shut down,shutdown,"
                  "turn off the device,power off,reboot,restart,log out,lock the"},
        {"network", "wifi,wi fi,kablosuz,internet,bluetooth,kulakli,hoparlor bagla,vpn,tailscale,modem,router,"
                    "headphone,headset,earbud,ip adres,ip address,ethernet,dns"},
        {"retro", "oyun.,oyunu,oyna.,oynamak,emulator,rom.,romlar,gameboy,game boy,nintendo,playstation,sega,"
                  "mario,game.,games.,gamepad"},
        {"media", "muzik,sarki,video,film,album,podcast,music,song,movie,listen,dinle,izle.,izlemek"},
        {"files", "dosya,klasor,usb,flas bellek,kopyala,cop kutusu,fotograf,indirilen,file.,files,folder,copy,"
                  "download,photo,picture,trash,delete a"},
        {"ssh", "ssh,sunucu,uzaktaki,server,remote"},
        {"pins", "pin.,pinler,gpio,i2c,sensor,led.,role."},
        {"store", "yukle,program kur,uygulama kur,kurmak ist,uygulama indir,paket,install,magaza,store,app store"},
        {"system", "sicak,isini,yavas,bellek,islemci,sistem,guncelle,servis,ram.,cpu,pil.,disk dol,hot.,slow,memory,"
                   "processor,update,upgrade,service,battery"},
        {"settings", "ayar,tema.,temayi,temasi,renk,parlak,ekran koruyucu,ses ac,ses kis,sesi ac,sesi kis,setting,theme,colour,color,"
                     "brightness,screen saver,screensaver,volume"},
        {"terminal", "terminal,komut,command line,shell,konsol ac"},
        {"apps", "uygulamalar,butun uygulama,tum uygulama,all app,my apps"},
    };
    return bestOf(screens, question);
}

QString searchWordsFor(const QString &question)
{
    // Every result was looked up in Debian Trixie and finds programs.
    static constexpr Entry programs[] = {
        {"image editor", "fotograf duzenle,resim duzenle,photo edit,edit photo,image edit"},
        {"drawing program", "cizim,cizmek,resim yap,boyama,drawing,to draw,painting"},
        {"disk usage", "disk kullanim,diski ne doldur,yer kapla,disk usage,disk space"},
        {"note-taking", "not al,not tut,notlar,take notes,note taking"},
        {"ebook reader", "e kitap,ekitap,kitap oku,ebook,e book,read books"},
        {"chess", "satranc,chess"},
        {"calculator", "hesap makine,calculator"},
        {"spreadsheet", "hesap tablo,elektronik tablo,excel,spreadsheet"},
        {"word processor", "belge yaz,word dosya,docx,word processor"},
        {"web browser", "tarayici,web browser,browse the web"},
        {"email client", "e posta,eposta,mail,email"},
        {"torrent", "torrent"},
        {"weather", "hava durumu,weather"},
        {"calendar", "takvim,calendar"},
        {"todo list", "yapilacak,to do,todo"},
        {"pdf viewer", "pdf"},
        {"video editor", "video duzenle,video kes,edit video,video edit"},
        {"podcast", "podcast"},
        {"screenshot", "ekran goruntusu,ekran alinti,screenshot"},
        {"password manager", "parola sakla,parola yonet,sifre sakla,sifre yonet,password"},
        {"dictionary", "sozluk,dictionary"},
        {"file archiver", "zip,sikistir,arsiv ac,archive"},
        {"text editor", "metin duzenle,text edit"},
        {"rss reader", "rss,haber oku,news"},
    };
    return bestOf(programs, question);
}

Talk talkIn(const QString &question)
{
    static const QStringList greetings{
        QStringLiteral("selam"), QStringLiteral("selamlar"), QStringLiteral("merhaba"), QStringLiteral("merhabalar"),
        QStringLiteral("slm"), QStringLiteral("mrb"), QStringLiteral("gunaydin"), QStringLiteral("iyi gunler"),
        QStringLiteral("iyi aksamlar"), QStringLiteral("iyi geceler"), QStringLiteral("naber"), QStringLiteral("ne haber"), QStringLiteral("nasilsin"),
        QStringLiteral("nasil gidiyor"), QStringLiteral("how is it going"),
        QStringLiteral("hi"), QStringLiteral("hello"), QStringLiteral("hey"), QStringLiteral("good morning"),
        QStringLiteral("good evening"), QStringLiteral("how are you")};
    static const QStringList thanks{
        QStringLiteral("tesekkurler"), QStringLiteral("tesekkur ederim"), QStringLiteral("sagol"), QStringLiteral("sag ol"),
        QStringLiteral("eyvallah"), QStringLiteral("thanks"), QStringLiteral("thank you"), QStringLiteral("thx")};
    static const QStringList who{
        QStringLiteral("kimsin"), QStringLiteral("sen kimsin"), QStringLiteral("adin ne"), QStringLiteral("ne yapabilirsin"),
        QStringLiteral("neler yapabilirsin"), QStringLiteral("yardim"), QStringLiteral("who are you"),
        QStringLiteral("what can you do"), QStringLiteral("help")};
    QString text = plain(question);
    if (text.endsWith(QLatin1String(" katip")))
        text.chop(6);
    if (greetings.contains(text))
        return Talk::Greeting;
    if (thanks.contains(text))
        return Talk::Thanks;
    if (who.contains(text))
        return Talk::Who;
    static const QRegularExpression current(QStringLiteral(
        "(^| )(hava (nasil|durumu)|haberler|son dakika|dolar kac|euro kac|the weather|weather (today|tomorrow)|the news)( |$)"));
    return current.match(text).hasMatch() ? Talk::Current : Talk::None;
}

bool asksMeaning(const QString &question)
{
    const QString text = plain(question);
    static const QRegularExpression turkish(QStringLiteral(
        " (ne demek|ne demektir|ne anlama gelir|ne ise yarar)$"));
    static const QRegularExpression english(QStringLiteral(
        "^(what (is|are) an? .+|what does .+ mean|meaning of .+)$"));
    if (turkish.match(text).hasMatch() || english.match(text).hasMatch())
        return true;
    // "X nedir" and "what is X" may also ask about the device: "sorun nedir", "adresim nedir".
    static const QRegularExpression nedir(QStringLiteral("^(.+) nedir$"));
    static const QRegularExpression whatIs(QStringLiteral("^what is ([a-z0-9]+)$"));
    static const QStringList about{
        QStringLiteral("sorun"), QStringLiteral("sorunu"), QStringLiteral("hata"), QStringLiteral("hatasi"),
        QStringLiteral("sebep"), QStringLiteral("sebebi"), QStringLiteral("neden"), QStringLiteral("nedeni"),
        QStringLiteral("durum"), QStringLiteral("durumu"), QStringLiteral("bu"), QStringLiteral("su"), QStringLiteral("o"),
        QStringLiteral("wrong"), QStringLiteral("this"), QStringLiteral("that"), QStringLiteral("it"),
        QStringLiteral("happening"), QStringLiteral("running")};
    if (const auto match = whatIs.match(text); match.hasMatch())
        return !about.contains(match.captured(1));
    if (const auto match = nedir.match(text); match.hasMatch()) {
        const QString last = match.captured(1).section(QLatin1Char(' '), -1);
        return !about.contains(last) && !last.endsWith(QLatin1String("im")) && !last.endsWith(QLatin1String("um"));
    }
    return false;
}

bool asksHow(const QString &question, int lastExitCode)
{
    const QString text = plain(question);
    if (text.isEmpty())
        return false;
    static const QRegularExpression how(QStringLiteral("(^| )(nasil|how (do|can|to))( |$)"));
    // Words that point at what is on the screen.
    static const QRegularExpression last(QStringLiteral(
        "(^| )(hata|komut|cikti|neden|niye|olmadi|calismadi|acikla|error|output|command|why|fail|wrong|explain"
        "|(bu|bunu|this|that)( |$))"));
    if (last.match(text).hasMatch())
        return false;
    return lastExitCode == 0 || how.match(text).hasMatch();
}

bool isQuestion(const QString &text)
{
    static const QRegularExpression turkish(QStringLiteral(
        "(^| )(ne|nedir|nasil|neden|niye|nerede|neresi|nereye|hangi|hangisi|kim|kimdir|kac|mi|mu|kadar|anlat)( |$)"));
    static const QRegularExpression english(QStringLiteral(
        "^(what|which|who|whose|why|how|where|when|is|are|do|does|did|can|could|tell|explain) "));
    const QString line = plain(text);
    return text.trimmed().endsWith(QLatin1Char('?')) || turkish.match(line).hasMatch() || english.match(line).hasMatch();
}

bool aboutDevice(const QString &question)
{
    // Beginnings of words, as in the lists above.
    static const QRegularExpression words(QStringLiteral(
        "(^| )(yavas|hizli|sicak|isin|sogu|fan|islemci|bellek|ram|disk|depola|yer |alan|pil|batarya|sarj|servis|surec|"
        "program|uygulama|dosya|klasor|sunucu|baglan|baglant|kopu|internet|wifi|wi fi|ag |agi|ip |adres|dns|vpn|"
        "bluetooth|kulaklik|ses|ekran|cihaz|sorun|hata|calis|acil|kapan|dolu|bos|izin|guncel|kullan|"
        "kur|sil|kopyala|tasi |indir|yukle|bul |bulurum|komut|terminal|paket|install|remove|delete|copy|move|rename|find|"
        "list|command|terminal|package|download|"
        "slow|fast|hot|warm|cool|cpu|process|memory|storage|space|battery|charg|service|app|file|folder|server|"
        "connect|network|address|sound|screen|device|problem|wrong|error|fail|work|open|start|stop|full|free|"
        "permission|update|use|running|"
        "(bu|bunu|bunun|burada|it|this|that|here)( |$))"));
    return words.match(plain(question) + QLatin1Char(' ')).hasMatch() || !screenFor(question).isEmpty();
}

bool asksToDo(const QString &question)
{
    static const QRegularExpression english(QStringLiteral(
        "^(please )?(find|list|count|copy|move|rename|delete|remove|compress|extract|unpack|zip|unzip|download|create|make|"
        "search|sort|kill|mount|unmount) "));
    static const QRegularExpression turkish(QStringLiteral(
        " (bul|listele|say|kopyala|tasi|sil|sikistir|indir|olustur|sirala|ara|cikar)$"));
    // These point at what is on the screen.
    static const QRegularExpression here(QStringLiteral("(^| )(it|this|that|these|here|bu|bunu|bunlari|burada|sunu|onu)( |$)"));
    const QString text = plain(question);
    return !here.match(text).hasMatch() && (english.match(text).hasMatch() || turkish.match(text).hasMatch());
}

QString languageOf(const QString &question, const QString &otherwise)
{
    static const QRegularExpression letters(QStringLiteral("[\u00e7\u011f\u0131\u015f\u00c7\u011e\u0130\u015e]"));
    if (letters.match(question).hasMatch())
        return QStringLiteral("tr");
    static const QRegularExpression turkish(QStringLiteral(
        "(^| )(bir|bu|ne|nedir|nasil|neden|niye|nerede|neresi|hangi|hangisi|kim|kac|icin|mi|mu|var|yok|bana|sen|"
        "benim|ve|ile|kadar|demek|nasilsin|selam|merhaba|kurulur|yapilir|degil|cok|en)( |$)"));
    static const QRegularExpression english(QStringLiteral(
        "(^| )(the|a|an|is|are|do|does|did|what|which|who|why|how|where|when|can|my|i|you|to|of|for|it|and|me|in)( |$)"));
    const QString text = plain(question);
    int tr = 0;
    int en = 0;
    for (auto it = turkish.globalMatch(text); it.hasNext(); it.next())
        ++tr;
    for (auto it = english.globalMatch(text); it.hasNext(); it.next())
        ++en;
    if (tr == en)
        return otherwise;
    return tr > en ? QStringLiteral("tr") : QStringLiteral("en");
}

} // namespace assistant
