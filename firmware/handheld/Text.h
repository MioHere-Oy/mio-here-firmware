#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>
namespace handheld {
// U8g2's 6x10 full Latin font covers ISO-8859-1. Consume an unsupported
// Unicode scalar as one visible fallback, never a partial UTF-8 sequence.
constexpr unsigned rowBytes = 43;
inline unsigned advance(const char *s) {
  uint8_t first = *s;
  if (!first)
    return 0;
  if (first < 0xc2 || first > 0xf4)
    return 1;
  unsigned n = first < 0xe0 ? 2 : first < 0xf0 ? 3 : 4;
  for (unsigned i = 1; i < n; ++i)
    if ((s[i] & 0xc0) != 0x80)
      return 1;
  if ((first == 0xe0 && uint8_t(s[1]) < 0xa0) ||
      (first == 0xed && uint8_t(s[1]) >= 0xa0) ||
      (first == 0xf0 && uint8_t(s[1]) < 0x90) ||
      (first == 0xf4 && uint8_t(s[1]) >= 0x90))
    return 1;
  return n;
}
inline unsigned glyphs(const char *s) {
  unsigned n = 0;
  while (*s) {
    s += advance(s);
    ++n;
  }
  return n;
}
inline void slice(char (&out)[rowBytes], const char *s, unsigned skip,
                  unsigned width) {
  while (*s && skip) {
    s += advance(s);
    --skip;
  }
  unsigned pos = 0;
  for (unsigned i = 0; i < width && i < 21 && *s; ++i) {
    unsigned n = advance(s);
    if (n == 2 && (uint8_t(*s) == 0xc3 ||
                   (uint8_t(*s) == 0xc2 && uint8_t(s[1]) >= 0xa0))) {
      out[pos++] = s[0];
      out[pos++] = s[1];
    } else if (n == 1 && *s >= 32 && *s <= 126)
      out[pos++] = *s;
    else
      out[pos++] = (*s == '\n' || *s == '\r' || *s == '\t') ? ' ' : '?';
    s += n;
  }
  out[pos] = 0;
}
struct Translation {
  const char *en;
  const char *fi;
};
constexpr Translation labels[] = {
    {"Tag", "Tag"},
    {"No messages", "Ei viestejä"},
    {"OK Write  Back Tags", "OK Kirjoita Tak. Tag"},
    {"Withdraw area", "Peru alue"},
    {"Withdrawal queued", "Peruminen jonossa"},
    {"Enable discovery", "Ota haku käyttöön"},
    {"Share Tag first", "Jaa Tag ensin"},
    {"Sharing cancelled", "Jako peruttu"},
    {"Fix expired", "Sijainti vanheni"},
    {"Area queued", "Alue jonossa"},
    {"All radio Tags", "Radion kaikki tagit"},
    {"No GPS needed", "GPS ei tarpeen"},
    {"Delivery may fail", "Toimitus voi estyä"},
    {"One public area", "Yksi julkinen alue"},
    {"GPS off by default", "GPS oletuksena pois"},
    {"OK Locate  Back Exit", "OK Paikanna Tak. Pois"},
    {"Share once?", "Jaetaanko kerran?"},
    {"OK Send  Back Cancel", "OK Lähetä Tak. Peru"},
    {"Finding GPS fix", "GPS-paikannus"},
    {"Back Cancel", "Takaisin Peru"},
    {"No GPS fix", "Ei GPS-sijaintia"},
    {"OK Area", "OK Alue"},
    {"Offline map", "Offline-kartta"},
    {"Map removed", "Kartta poistettu"},
    {"Remove offline map?", "Poista kartta?"},
    {"Open map in App", "Avaa sovellus ja"},
    {"Map tools > Copy", "kopioi kartta"},
    {"#Map OK", "#Kartta OK"},
    {"Key test", "Näppäintesti"},
    {"Keypad connected", "Näppäimistö löytyi"},
    {"Check keypad", "Tarkista näppäimistö"},
    {"Back pin: GPIO", "Paluu GPIO"},
    {"Back pin: NFC", "Paluu NFC"},
    {"Hold DEL to go back", "Palaa pitämällä DEL"},
    {"All messages","Kaikki viestit"},
    {"Private chats","Yksityisviestit"},
    {"Nearby","Lähialue"},
    {"OK Stop discovery","OK Lopeta haku"},
    {"OK Start discovery","OK Aloita haku"},
    {"1-4 Pages  OK Open","1-4 Sivut  OK Avaa"},
    {"Nodes","Solmut"},
    {"Settings","Asetukset"},
    {"Tag channels", "Tag-kanavat"},
    {"Messages", "Viestit"},
    {"No nodes heard","Ei kuultuja solmuja"},
    {"# Nodes","# Solmut"},
    {"*ID #Nodes","*ID #Solmut"},
    {"Heard nodes", "Kuullut solmut"},
    {"Recent", "Kuultu"},
    {"Use App discovery", "Käytä sovellusta"},
    {"Off. Recall failed", "Pois. Peru ei mennyt"},
    {"Discovery retry", "Uusi hakuyritys"},
    {"Discovery", "Löydettävyys"},
    {"Radio details", "Radion tiedot"},
    {"Advanced","Lisäasetukset"},
    {"Discovery timing","Haun ajoitus"},
    {"Radio activity","Radioliikenne"},
    {"Routing changed","Reititys muuttui"},
    {"Nothing overwritten","Ei muutoksia"},
    {"OK Reload  Back Exit","OK Lataa  Tak. Pois"},
    {"Budget","Varaa"},
    {"Uptime","Käynti"},
    {"< > Pages  Back Exit","< > Sivut  Tak. Pois"},
    {"Save routing?","Tallenna reititys?"},
    {"Save timing?","Tallenna ajoitus?"},
    {"Interval","Aikaväli"},
    {"This T9 only","Vain tämä T9"},
    {"Recent window","Havaintoaika"},
    {"* # Larger steps","* # Isommat askeleet"},
    {"0 Stage defaults","0 Oletusarvot"},
    {"Timing saved","Ajoitus tallennettu"},
    {"Routing", "Reititys"},
    {"Signed feeds", "Tiedotteet"},
    {"Language", "Kieli"},
    {"Ready", "Valmis"},
    {"Check Device", "Katso radio"},
    {"on", "on"},
    {"off", "ei"},
    {"Offline directory", "Paikallinen luettelo"},
    {"Subscribe?", "Tilataanko?"},
    {"MioHere verified", "MioHere vahvistanut"},
    {"Not verified", "Ei vahvistettu"},
    {"OK Review  Back Exit", "OK Katso  Tak. Pois"},
    {"Key conflict", "Avainristiriita"},
    {"Subscribed", "Tilattu"},
    {"Add signing key", "Lisää avain"},
    {"News", "Uusi"},
    {"OK Read  DEL Remove", "OK Lue  DEL Poista"},
    {"Ed25519 key (hex)", "Ed25519-avain (hex)"},
    {"Remove signing key?", "Poistetaanko avain?"},
    {"OK Remove  Back No", "OK Poista  Tak. Ei"},
    {"Imported public key", "Tuotu julkinen avain"},
    {"< News", "< Uutiset"},
    {"Signature verified", "Allekirjoitus OK"},
    {"No signed news", "Ei tiedotteita"},
    {"> Imported key", "> Tuotu avain"},
    {"Add Tag", "Lisää Tag"},
    {"* Unshare", "* Piilota"},
    {"* Share", "* Jaa"},
    {"No recent areas", "Ei tuoreita alueita"},
    {"Approximate only", "Vain likimääräinen"},
    {"Stop listening?", "Lopeta kuuntelu?"},
    {"OK Stop  Back Cancel", "OK Lopeta Tak. Peru"},
    {"Node public key", "Solmun julkinen avain"},
    {"Back Home", "Takaisin alkuun"},
    {"New Tag", "Uusi Tag"},
    {"Private message", "Yksityisviesti"},
    {"Battery unknown", "Akku tuntematon"},
    {"Authorization", "Valtuutus"},
    {"Bluetooth", "Bluetooth"},
    {"Check device keys", "Tarkista avaimet"},
    {"Open MioHere App", "Avaa MioHere"},
    {"Recovery credentials", "Palautustiedot"},
    {"Or contact support", "Tai ota yhteys tukeen"},
    {"Time needed", "Aika puuttuu"},
    {"Connect the App", "Yhdistä sovellus"},
    {"to sync phone time", "ajan täsmäykseen"},
    {"Then retry", "Yritä uudelleen"},
    {"Outside valid dates", "Ei voimassa nyt"},
    {"Check phone time", "Tarkista kellonaika"},
    {"Reconnect the App", "Yhdistä uudelleen"},
    {"Sync age", "Synk. ikä"},
    {"Phone time synced", "Aika täsmäytetty"},
    {"Radio access ready", "Radio käytettävissä"},
    {"Status unavailable", "Tila ei tiedossa"},
    {"Pairing data error", "Paritietojen virhe"},
    {"Contact support", "Ota yhteys tukeen"},
    {"Phone connected", "Puhelin yhdistetty"},
    {"To change phones", "Vaihda puhelinta"},
    {"unpair in the App", "Poista pari sovell."},
    {"or reset with RST", "tai paina RST"},
    {"Connecting", "Yhdistetään"},
    {"Check your phone", "Katso puhelinta"},
    {"Wait for pairing", "Odota paritusta"},
    {"Phone paired", "Pari muodostettu"},
    {"Waiting to reconnect", "Odottaa yhteyttä"},
    {"Not advertising", "Ei mainosta"},
    {"Use paired phone", "Käytä paripuhelinta"},
    {"RST clears pairing", "RST poistaa parin"},
    {"Pairing closed", "Paritus suljettu"},
    {"Press RST once", "Paina RST kerran"},
    {"to pair a phone", "paritusta varten"},
    {"Check again shortly", "Tarkista pian"},
    {"Pairing open", "Paritus avoinna"},
    {"Scan for radios", "Etsi radioita"},
    {"Choose MioHere T9", "Valitse MioHere T9"},
    {"< > Pages  Back Home", "< > Sivut  Tak. Koti"},
    {"Authorized", "Valtuutettu"},
    {"Restore with App", "Palauta sovelluksella"},
    {"Sync phone time", "Synkronoi puhelin"},
    {"Received", "Vastaanotettu"},
    {"Queued", "Jonossa"},
    {"Page","Sivu"},
    {"Waiting", "Odottaa"},
    {"Delivered", "Toimitettu"},
    {"No confirmation", "Ei kuittausta"},
    {"Unignore", "Salli"},
    {"Ignore", "Ohita"},
    {"OK Private message", "OK Yksityisviesti"},
    {"OK Save  Back Cancel", "OK Tallenna Tak. Peru"},
    {"Max hops", "Hyppyraja"},
    {"Path hash bytes", "Tiivisteen tavut"},
    {"RX delay factor", "RX-viivekerroin"},
    {"Flood delay factor", "Tulvan viivekerroin"},
    {"Direct delay factor", "Suora viivekerroin"},
    {"Storage error", "Tallennusvirhe"},
    {"Unignore first", "Salli lähettäjä"},
    {"Check auth / time", "Tarkista lupa ja aika"},
    {"Send failed. Retry", "Virhe. Yritä taas"},
    {"Discovery on", "Löydettävyys päällä"},
    {"Discovery off", "Löydettävyys pois"},
    {"Check key / capacity", "Tarkista avain / tila"},
    {"Not saved", "Ei tallennettu"},
    {"Tags changed. Select", "Valitse Tag taas"},
    {"Max 4 shared Tags", "Enintään 4 Tagia"},
    {"Share if discovery", "Jako haun aikana"},
    {"No longer shared", "Jako lopetettu"},
    {"Disconnect to edit", "Katkaise yhteys"},
    {"Channel changed", "Kanava muuttui"},
    {"Use a-z 0-9 or dash", "Käytä a-z 0-9 tai -"},
    {"Disconnect to add", "Katkaise yhteys"},
    {"Channel table full", "Kanavalista täynnä"},
    {"Ignore list full", "Ohituslista täynnä"},
    {"Ignored locally", "Ohitettu laitteella"},
    {"Ignore removed", "Ohitus poistettu"},
    {"Not saved. Retry", "Yritä taas"},
    {"Routing saved", "Reititys tallennettu"},
    {"OK Open    Back Exit", "OK Avaa  Tak. Poistu"},
    {"OK Confirm  DEL Erase", "OK Hyväksy DEL Poista"},
    {"Language saved", "Kieli tallennettu"},
    {"Mode", "Tila"},
    {"Report", "Ilmoita"},
    {"Report message","Ilmoita viesti"},
    {"App > Device","Sovellus > Laite"},
    {"Text, node and time","Teksti, solmu ja aika"},
    {"Read within 60 s","Lue 60 s kuluessa"},
    {"To paired phone only","Vain paripuhelimeen"},
    {"OK Allow  Back Cancel","OK Salli Tak. Peru"},
    {"Review on phone","Tarkista puhelimessa"},
    {"Sender", "Lähettäjä"},
    {"Key not heard", "Avain puuttuu"},
    {"Node", "Solmu"},
    {"Hops", "Hyppyjä"},
    {"Key", "Avain"},
    {"Map", "Kartta"},
    {"in view", "alueella"},
    {"Alerts", "Ilmoitukset"},
    {"Ignored nodes", "Ohitetut solmut"},
    {"New nodes", "Uudet solmut"},
    {"Tags: Left for sound", "Tagit: vasen = ääni"},
    {"OK Toggle", "OK Vaihda"},
    {"Ignore reason", "Ohituksen syy"},
    {"Spam", "Roskaposti"},
    {"Abuse", "Häirintä"},
    {"Excess traffic", "Liikaa viestejä"},
    {"Unspecified", "Ei syytä"},
    {"Write a reason", "Kirjoita syy"},
    {"Enter a reason", "Anna syy"},
    {"Ignored", "Ohitetut"},
    {"No ignored nodes", "Ei ohitettuja"},
    {"OK Allow  Back No", "OK Salli Tak. Ei"},
    {"< Edit  OK Unignore","< Muokkaa  OK Salli"},
    {"Reason saved","Syy tallennettu"},
    {"Sound", "Ääni"},
    {"Alert list full", "Lista täynnä"},
    {"Avatar", "Kuvake"},
    {"Avatar saved", "Kuvake tallennettu"},
    {"Message full", "Viesti täynnä"},
    {"Up Emoji  OK Send", "Ylös Emoji  OK Lähetä"},
    {"Delegated signer", "Valtuutettu avain"},
    {"Grant expired", "Valtuutus päättynyt"},
    {"< Label    > Key", "< Nimi    > Avain"},
    {"Chats", "Keskustelut"},
    {"Unread", "Lukematta"},
    {"No chats", "Ei keskusteluja"},
    {"Message expired", "Viesti poistui"},
    {"Refresh chats", "Päivitä keskustelut"},
    {"Contacts", "Yhteystiedot"},
    {"Local label", "Oma nimi"},
    {"Contacts full", "Nimilista täynnä"},
    {"Enter a label", "Kirjoita nimi"},
    {"No contacts", "Ei yhteystietoja"},
    {"< Label  OK Message", "< Nimi  OK Viesti"},
    {"Remove contact?", "Poista yhteystieto?"},
    {"DEL Remove  > Key", "DEL Poista  > Avain"},
    {"est.", "arv."}};
inline const char *translate(bool fi, const char *s) {
  if (fi)
    for (auto &entry : labels)
      if (!strcmp(s, entry.en))
        return entry.fi;
  return s;
}
} // namespace handheld
