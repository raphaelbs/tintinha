// Translations. Pick the language in Settings > Screen & sound > Language.
//
// Columns: English, Português (Brasil), Español, Français, Deutsch, 中文 (简体).
// Strings are UTF-8. printf-style placeholders must stay in the same order in every
// language. \1 and \2 draw the symbols of the upper and lower buttons. To add a language: append a column to every row, a name to LANG_NAMES
// and a day-name row in i18n.cpp, and bump LANG_COUNT.
#pragma once
#include <stdint.h>

enum Lang : uint8_t { LANG_EN, LANG_PT, LANG_ES, LANG_FR, LANG_DE, LANG_ZH, LANG_COUNT };

// clang-format off
#define I18N_STRINGS(X) \
  /* status screens */ \
  X(FREE,          "Free", "Livre", "Libre", "Libre", "Frei", "空闲") \
  X(FREE_UNTIL,    "Free until", "Livre até", "Libre hasta", "Libre avant", "Frei bis", "空闲至") \
  X(BUSY,          "In a meeting", "Em reunião", "En reunión", "En réunion", "Im Meeting", "会议中") \
  X(END_AT,        "until", "até", "hasta", "fin", "bis", "至") \
  X(TIME_RANGE,    "%s to %s", "%s às %s", "%s a %s", "%s à %s", "%s bis %s", "%s 至 %s") \
  X(MIN_UNIT,      "min", "min", "min", "min", "Min.", "分钟") \
  X(HOUR_UNIT,     "h", "h", "h", "h", "h", "时") \
  X(MEETING_OVER,  "Meeting over?", "A reunião acabou?", "¿Terminó la reunión?", "Réunion terminée ?", "Termin beendet?", "会议结束了吗？") \
  X(OK,            "OK", "OK", "OK", "OK", "OK", "确定") \
  X(CANCEL,        "Cancel", "Cancelar", "Cancelar", "Annuler", "Abbrechen", "取消") \
  X(NO_TITLE,      "(no title)", "(sem título)", "(sin título)", "(sans titre)", "(ohne Titel)", "（无标题）") \
  X(OFFLINE,       "Offline", "Sem rede", "Sin red", "Hors ligne", "Offline", "离线") \
  X(LOW_BATT,      "Low", "Fraca", "Baja", "Faible", "Niedrig", "电量低") \
  X(SYNCING,       "Syncing...", "Sincronizando", "Sincronizando", "Synchro...", "Sync läuft", "同步中...") \
  X(SYNC_FIRST,    "Let me", "Deixa", "¡A", "Fais", "Mal", "我来") \
  X(SYNC_LAST,     "look!", "eu ver!", "ver!", "voir !", "sehen!", "看看！") \
  X(TOMORROW,      "Tomorrow", "Amanhã", "Mañana", "Demain", "Morgen", "明天") \
  X(CANT_SYNC,     "Can't sync", "Sem sincronia", "Sin sincronizar", "Synchro échouée", "Sync fehlgeschlagen", "无法同步") \
  X(PRESS_PLOC,    "Press \2 (bottom) to retry.", "Aperte \2 (embaixo) e tente de novo.", "Pulsa \2 (abajo) para reintentar.", "Appuie sur \2 (en bas) pour réessayer.", "\2 (unten) drücken: neuer Versuch.", "按 \2（下方）重试。") \
  X(PRESS_WIFI,    "Press \2 (bottom) to set up Wi-Fi.", "Aperte \2 (embaixo) e configure o Wi-Fi.", "Pulsa \2 (abajo) para configurar el Wi-Fi.", "Appuie sur \2 (en bas) pour régler le Wi-Fi.", "\2 (unten) drücken, um WLAN einzurichten.", "按 \2（下方）设置 Wi-Fi。") \
  X(KEY_OPEN,      "Open", "Abrir", "Abrir", "Ouvrir", "Öffnen", "打开") \
  X(KEY_SELECT,    "Select", "Escolher", "Elegir", "Choisir", "Wählen", "选择") \
  X(KEY_NEXT,      "Next", "Próximo", "Siguiente", "Suivant", "Weiter", "下一个") \
  X(KEY_MENU,      "Menu", "Menu", "Menú", "Menu", "Menü", "菜单") \
  X(CHARGE_ME,     "Charge me", "Me carregue", "Cárgame", "Recharge-moi", "Lade mich", "请充电") \
  X(BATT_EMPTY,    "Battery is almost empty.", "A bateria está quase vazia.", "La batería está casi vacía.", "La batterie est presque vide.", "Der Akku ist fast leer.", "电池电量即将耗尽。") \
  X(PRESS_AFTER,   "Press a button after charging.", "Aperte um botão depois de carregar.", "Pulsa un botón tras cargar.", "Appuie sur un bouton après la charge.", "Nach dem Laden Taste drücken.", "充电后按任意键。") \
  X(USB_MODE,      "USB mode", "Modo USB", "Modo USB", "Mode USB", "USB-Modus", "USB 模式") \
  X(AWAKE_FLASH,   "Awake for flashing.", "Acordado para gravação.", "Despierto para grabar.", "Éveillé pour le flash.", "Wach zum Flashen.", "保持唤醒以便烧录。") \
  X(SLEEPS_60,     "Press a button to leave, or wait 60 s.", "Aperte um botão para sair ou espere 60 s.", "Pulsa un botón para salir o espera 60 s.", "Appuie sur un bouton ou attends 60 s.", "Taste drücken oder 60 s warten.", "按任意键退出，或等待 60 秒。") \
  /* menus */ \
  X(BACK,          "< Back", "< Voltar", "< Volver", "< Retour", "< Zurück", "< 返回") \
  X(NOTHING_HERE,  "Nothing here", "Nada aqui", "Nada aquí", "Rien ici", "Nichts hier", "无内容") \
  X(NO_MEETINGS,   "No upcoming meetings", "Nenhuma reunião à vista", "Sin reuniones a la vista", "Aucune réunion à venir", "Keine Termine geplant", "暂无会议安排") \
  X(MEETINGS,      "Meetings", "Reuniões", "Reuniones", "Réunions", "Termine", "会议") \
  X(WIFI,          "Wi-Fi", "Wi-Fi", "Wi-Fi", "Wi-Fi", "WLAN", "Wi-Fi") \
  X(SETTINGS,      "Settings", "Ajustes", "Ajustes", "Réglages", "Einstellungen", "设置") \
  X(INFO,          "Info", "Info", "Info", "Infos", "Info", "信息") \
  X(EXIT,          "Exit", "Sair", "Salir", "Quitter", "Beenden", "退出") \
  X(GROUP_SYNC,    "Sync", "Sincronização", "Sincronización", "Synchronisation", "Synchronisierung", "同步") \
  X(GROUP_WHICH,   "Which meetings", "Quais reuniões", "Qué reuniones", "Quelles réunions", "Welche Termine", "哪些会议") \
  X(REMINDERS,     "Reminders", "Lembretes", "Recordatorios", "Rappels", "Erinnerungen", "提醒") \
  X(COUNTDOWN,     "Countdown", "Contagem", "Cuenta atrás", "Décompte", "Countdown", "倒计时") \
  X(TONES,         "Ringtones", "Toques", "Tonos", "Sonneries", "Klingeltöne", "铃声") \
  X(MEETING_START, "Start", "Início", "Inicio", "Début", "Beginn", "开始") \
  X(TONE_DROPS,    "Drops", "Gotas", "Gotas", "Gouttes", "Tropfen", "水滴") \
  X(TONE_CALL,     "Call", "Chamada", "Llamada", "Appel", "Anruf", "呼叫") \
  X(TONE_PULSE,    "Pulse", "Pulso", "Pulso", "Pulsation", "Puls", "脉冲") \
  X(TONE_PLINK,    "Plink", "Plim", "Plin", "Pling", "Pling", "叮") \
  X(TONE_CHIRP,    "Chirp", "Piu-piu", "Pío pío", "Cui-cui", "Piep", "啾啾") \
  X(TONE_BIRDSONG, "Birdsong", "Trinado", "Trino", "Gazouillis", "Zwitschern", "鸟鸣") \
  X(TONE_PLIC_PLOC, "Plic-ploc", "Plic-ploc", "Plic-ploc", "Plic-ploc", "Plitsch-platsch", "滴答") \
  X(TONE_HELLO,    "Hello", "Olá", "Hola", "Coucou", "Hallo", "你好") \
  X(TONE_SERENADE, "Serenade", "Serenata", "Serenata", "Sérénade", "Ständchen", "小夜曲") \
  X(TONES_CLASSIC, "Classics", "Clássicos", "Clásicos", "Classiques", "Klassiker", "经典") \
  X(SILENT,        "Silent", "Silencioso", "Silencio", "Silencieux", "Lautlos", "静音") \
  X(ANIMATIONS,    "Animations", "Animações", "Animaciones", "Animations", "Animationen", "动画") \
  X(TEST_SCREEN,   "Test screen", "Testar tela", "Probar pantalla", "Tester l'écran", "Display testen", "测试屏幕") \
  X(TEST_TOUR,     "Real screens", "Telas reais", "Pantallas reales", "Vrais écrans", "Echte Ansichten", "实际界面") \
  X(TEST_INK,      "Ink", "Tinta", "Tinta", "Encre", "Tinte", "墨水") \
  X(FILM_1,        "Film the screen up close.", "Filme a tela bem de perto.", "Graba la pantalla de cerca.", "Filme l'écran de très près.", "Display nah filmen.", "近距离拍摄屏幕。") \
  X(FILM_2,        "Hold still, no flash.", "Sem mexer e sem flash.", "Sin moverte y sin flash.", "Sans bouger, sans flash.", "Ruhig halten, kein Blitz.", "保持不动，关闭闪光灯。") \
  X(FILM_3,        "It takes a minute.", "Leva um minuto.", "Tarda un minuto.", "Cela dure une minute.", "Dauert eine Minute.", "约需一分钟。") \
  X(FILM_KEYS,     "\2 starts    \1 leaves", "\2 começa    \1 sai", "\2 empieza    \1 sale", "\2 commence    \1 quitte", "\2 startet    \1 beendet", "\2 开始    \1 退出") \
  X(POWER_BOTH,    "Both", "Ambos", "Ambos", "Les deux", "Beides", "两者") \
  X(POWER_PERCENT, "Percentage", "Porcentagem", "Porcentaje", "Pourcentage", "Prozent", "百分比") \
  X(POWER_ICON,    "Icon", "Ícone", "Icono", "Icône", "Symbol", "图标") \
  /* weather and time of day */ \
  X(WEATHER,       "Weather", "Clima", "Clima", "Météo", "Wetter", "天气") \
  X(CITY,          "City", "Cidade", "Ciudad", "Ville", "Stadt", "城市") \
  X(CORRECT_CITY,  "Change city", "Corrigir cidade", "Cambiar ciudad", "Changer de ville", "Stadt ändern", "更改城市") \
  X(DETECT_CITY,   "Locate by IP", "Detectar pelo IP", "Detectar por IP", "Localiser par IP", "Ort über IP", "通过 IP 定位") \
  X(REFRESH_WX,    "Refresh", "Atualizar", "Actualizar", "Actualiser", "Aktualisieren", "刷新") \
  X(SOURCES,       "Sources", "Fontes", "Fuentes", "Sources", "Quellen", "来源") \
  X(WEATHER_WAIT,  "Checking weather...", "Buscando clima...", "Buscando clima...", "Recherche météo...", "Wetter wird geladen", "正在获取天气...") \
  X(NO_WEATHER,    "Weather unavailable", "Clima indisponível", "Clima no disponible", "Météo indisponible", "Keine Wetterdaten", "无法获取天气") \
  X(PICK_CITY,     "Choose a city", "Escolha a cidade", "Elige la ciudad", "Choisir une ville", "Stadt wählen", "选择城市") \
  X(NO_CITY,       "City not found", "Cidade não encontrada", "Ciudad no encontrada", "Ville introuvable", "Ort nicht gefunden", "未找到城市") \
  X(SEARCH,        "Search", "Buscar", "Buscar", "Rechercher", "Suchen", "搜索") \
  X(CITY_ASK,      "What city am I in?", "Em que cidade eu estou?", "¿En qué ciudad estoy?", "Je suis dans quelle ville ?", "In welcher Stadt bin ich?", "我在哪个城市？") \
  X(CITY_HINT,     "Enter a city, optionally followed by a comma and state. Pick the match on your badge.", "Digite a cidade. Se quiser, acrescente uma vírgula e o estado. Escolha o resultado no crachá.", "Escribe la ciudad y, si quieres, una coma y la región. Elige el resultado en la pantalla.", "Saisissez la ville, éventuellement suivie d’une virgule et de la région. Choisissez sur le badge.", "Stadt und optional nach einem Komma das Bundesland eingeben. Auf dem Badge auswählen.", "输入城市名，也可加上逗号和省名。在徽章上选择结果。") \
  X(CITY_SENT,     "Pick your city on my screen.", "Escolha a cidade na minha tela.", "Elige la ciudad en mi pantalla.", "Choisis la ville sur mon écran.", "Wähle die Stadt auf meinem Display.", "请在我的屏幕上选择城市。") \
  X(WX_SOURCE,     "IP location", "Cidade pelo IP", "Ciudad por IP", "Ville par IP", "Ort über IP", "IP 定位") \
  X(WX_CLEAR,      "Clear", "Céu limpo", "Despejado", "Dégagé", "Klar", "晴") \
  X(WX_PARTLY,     "Partly cloudy", "Poucas nuvens", "Pocas nubes", "Éclaircies", "Heiter", "少云") \
  X(WX_CLOUDY,     "Cloudy", "Nublado", "Nublado", "Nuageux", "Bewölkt", "多云") \
  X(WX_FOG,        "Fog", "Névoa", "Niebla", "Brouillard", "Nebel", "雾") \
  X(WX_DRIZZLE,    "Drizzle", "Garoa", "Llovizna", "Bruine", "Nieselregen", "毛毛雨") \
  X(WX_RAIN,       "Rain", "Chuva", "Lluvia", "Pluie", "Regen", "雨") \
  X(WX_STORM,      "Storm", "Tempestade", "Tormenta", "Orage", "Gewitter", "雷暴") \
  X(WX_SNOW,       "Snow", "Neve", "Nieve", "Neige", "Schnee", "雪") \
  X(WX_WIND,       "Wind", "Vento", "Viento", "Vent", "Wind", "风") \
  X(MORNING,       "Morning!", "Bom dia!", "¡Buen día!", "Bonjour !", "Morgen!", "早上好！") \
  X(AFTERNOON,     "Afternoon!", "Boa tarde!", "¡Buenas!", "Coucou !", "Hallo!", "下午好！") \
  X(NIGHT,         "Evening!", "Boa noite!", "¡Buenas noches!", "Bonsoir !", "Guten Abend!", "晚上好！") \
  X(REMINDER_COUNT,"Count", "Quantidade", "Cantidad", "Nombre", "Anzahl", "次数") \
  X(REMINDER_N,    "Reminder %d", "Lembrete %d", "Aviso %d", "Rappel %d", "Erinnerung %d", "提醒 %d") \
  X(MIN_BEFORE,    "%d min before", "%d min antes", "%d min antes", "%d min avant", "%d Min. vorher", "提前 %d 分钟") \
  X(MINUTES,       "%d min", "%d min", "%d min", "%d min", "%d Min.", "%d 分钟") \
  X(GROUP_SCREEN,  "Screen & sound", "Tela e som", "Pantalla y sonido", "Écran et son", "Anzeige & Ton", "屏幕和声音") \
  X(MANUAL,        "Manual", "Manual", "Manual", "Manuel", "Manuell", "手动") \
  X(BATTERY,       "Battery", "Bateria", "Batería", "Batterie", "Akku", "电池") \
  X(COLLECTING,    "Collecting data...", "Coletando dados...", "Recopilando datos...", "Collecte des données...", "Sammle Daten...", "正在收集数据...") \
  X(NOW,           "now", "agora", "ahora", "maint.", "jetzt", "现在") \
  X(ON_CABLE,      "cable", "cabo", "cable", "câble", "Kabel", "充电") \
  X(UPDATES,       "Updates", "Atualizações", "Actualizaciones", "Mises à jour", "Updates", "更新") \
  X(AUTOMATIC,     "Automatic", "Automáticas", "Automáticas", "Automatiques", "Automatisch", "自动") \
  X(CHECK_NOW,     "Check now", "Verificar agora", "Buscar ahora", "Vérifier", "Jetzt prüfen", "立即检查") \
  X(VERSION,       "Version", "Versão", "Versión", "Version", "Version", "版本") \
  X(CHECKING,      "Checking...", "Verificando...", "Buscando...", "Vérification...", "Prüfe...", "正在检查...") \
  X(UPDATING,      "Updating...", "Atualizando...", "Actualizando...", "Mise à jour...", "Aktualisiere...", "正在更新...") \
  X(DONT_UNPLUG,   "Restarts by itself", "Reinicia sozinho", "Se reinicia solo", "Redémarre seul", "Startet neu", "将自动重启") \
  X(UP_TO_DATE,    "Up to date", "Atualizado", "Actualizado", "À jour", "Aktuell", "已是最新") \
  X(CURRENT_VERSION,"Now: v%s", "Atual: v%s", "Actual: %s", "Actuel %s", "Jetzt: v%s", "当前 %s") \
  X(UPDATE_NEWS,   "I got news!", "Novidade!", "¡Novedades!", "Du nouveau !", "Neuigkeiten!", "有新版本！") \
  X(NEWS_MORE,     "and %d more", "e mais %d", "y %d más", "et %d de plus", "und %d weitere", "还有 %d 项") \
  X(NOT_NOW,       "Not now", "Agora não", "Ahora no", "Pas maintenant", "Jetzt nicht", "以后再说") \
  X(FILLING,       "Collecting...", "Coletando...", "Recogiendo...", "Je collecte...", "Ich sammle...", "收集中...") \
  X(UPDATE_OOPS,   "Oh no...", "Não deu...", "No salió...", "Raté...", "Schade...", "没成功…") \
  X(INSTALL,       "Install", "Instalar", "Instalar", "Installer", "Installieren", "安装") \
  X(CHECK_FAILED,  "Couldn't check", "Não deu para verificar", "No se pudo buscar", "Échec de vérification", "Prüfung fehlgeschlagen", "检查失败") \
  X(DIAGNOSTICS,   "Diagnostics", "Diagnóstico", "Diagnóstico", "Diagnostic", "Diagnose", "诊断") \
  X(DIAG_CRASHES,  "Crashes: %u", "Travamentos: %u", "Bloqueos: %u", "Plantages : %u", "Abstürze: %u", "崩溃：%u") \
  X(DIAG_SYNCS,    "Syncs: %u ok, %u failed", "Sincronias: %u ok, %u falhas", "Sincros: %u ok, %u fallos", "Synchros : %u ok, %u échecs", "Syncs: %u ok, %u Fehler", "同步：成功 %u，失败 %u") \
  X(DIAG_UPDATES,  "Failed updates: %u", "Atualizações com falha: %u", "Actualizaciones fallidas: %u", "Mises à jour ratées : %u", "Fehlgeschl. Updates: %u", "更新失败：%u") \
  X(DIAG_BATTERY,  "Battery per day: %s", "Bateria por dia: %s", "Batería por día: %s", "Batterie par jour : %s", "Akku pro Tag: %s", "每日耗电：%s") \
  X(SHARE,         "Share reports", "Enviar relatórios", "Enviar informes", "Envoyer rapports", "Berichte senden", "发送报告") \
  X(SHARE_ASK,     "Help improve?", "Ajudar a melhorar?", "¿Ayudar a mejorar?", "Aider à améliorer ?", "Mithelfen?", "帮助改进？") \
  X(SHARE_WHAT,    "Anonymous daily report", "Relatório anônimo diário", "Informe anónimo diario", "1 rapport anonyme/jour", "Anonymer Tagesbericht", "每日匿名报告") \
  X(SHARE_WITHOUT, "No Wi-Fi or calendar data", "Nada de Wi-Fi ou agenda", "Nada de Wi-Fi ni agenda", "Rien du Wi-Fi ni agenda", "Ohne WLAN & Kalender", "不含 Wi-Fi 和日历数据") \
  X(YES,           "Yes", "Sim", "Sí", "Oui", "Ja", "是") \
  X(NO,            "No", "Não", "No", "Non", "Nein", "否") \
  X(UPDATE_FAILED, "Update failed", "Falha na atualização", "Falló la actualización", "Échec de mise à jour", "Update fehlgeschlagen", "更新失败") \
  X(MOOD_NORMAL,   "Hi!", "Oi!", "¡Hola!", "Salut !", "Hallo!", "你好！") \
  X(MOOD_HAPPY,    "Free time!", "Tempo livre!", "¡Tiempo libre!", "Temps libre !", "Freie Zeit!", "有空啦！") \
  X(MOOD_PARTY,    "Friday!", "Sextou!", "¡Viernes!", "Vendredi !", "Freitag!", "周五啦！") \
  X(MOOD_SLEEP,    "Zzz...", "Zzz...", "Zzz...", "Zzz...", "Zzz...", "Zzz...") \
  X(MOOD_FOCUS,    "Focus!", "Foco!", "¡Foco!", "Concentrée", "Fokus!", "专注！") \
  X(MOOD_TIRED,    "So tired...", "Cansei...", "Agotada...", "Épuisée...", "So müde...", "好累…") \
  X(MOOD_SICK,     "No signal...", "Sem sinal...", "Sin señal...", "Pas de réseau", "Kein Netz...", "没信号…") \
  X(MOOD_HUNGRY,   "Charge me!", "Me carrega!", "¡Cárgame!", "Recharge-moi", "Lade mich!", "给我充电！") \
  X(MOOD_EATING,   "Yum!", "Nham!", "¡Ñam!", "Miam !", "Lecker!", "好吃！") \
  X(MOOD_HOLIDAY,  "Day off!", "Feriado!", "¡Festivo!", "Jour férié !", "Feiertag!", "放假啦！") \
  X(SYNC_EVERY,    "Sync every", "Sincronizar", "Sincronizar", "Synchro", "Sync alle", "同步间隔") \
  X(INACTIVE,      "Inactive hours", "Horário inativo", "Horas inactivas", "Heures creuses", "Ruhezeit", "休息时段") \
  X(BEDTIME,       "Sleep", "Dormir", "Dormir", "Coucher", "Schlaf", "入睡") \
  X(WAKE_TIME,     "Wake up", "Acordar", "Despertar", "Réveil", "Wecken", "起床") \
  X(WEEKENDS,      "Weekends", "Fins de semana", "Fines de semana", "Week-ends", "Wochenende", "周末") \
  X(SYNC,          "Sync", "Sincroniza", "Sincroniza", "Synchro", "Sync", "同步") \
  X(ON,            "On", "Ligado", "Sí", "Oui", "An", "开") \
  X(OFF,           "Off", "Desligado", "No", "Non", "Aus", "关") \
  X(SHOW_TITLES,   "Show titles", "Mostrar títulos", "Mostrar títulos", "Afficher titres", "Titel zeigen", "显示标题") \
  X(NEW_MEETINGS,  "New meetings", "Novas reuniões", "Reuniones nuevas", "Nouvelles réunions", "Neue Termine", "新会议") \
  X(ONLY_ME,       "Only me", "Só eu", "Solo yo", "Moi seul", "Nur ich", "仅我自己") \
  X(SHOWN_FREE,    "Shown as free", "Marcadas livre", "Marcadas libre", "Affichées libre", "Als frei", "显示为空闲") \
  X(ALERT,         "Alert", "Avisar", "Avisar", "Alerter", "Melden", "提醒") \
  X(IGNORE,        "Ignore", "Ignorar", "Ignorar", "Ignorer", "Ignorieren", "忽略") \
  X(CHIME,         "Chime", "Som", "Sonido", "Carillon", "Gong", "提示音") \
  X(START_CHIME,   "Start chime", "Som no início", "Sonido al inicio", "Son au début", "Ton zu Beginn", "开始提示音") \
  X(TEST_CHIME,    "Test chime", "Testar som", "Probar sonido", "Tester le carillon", "Gong testen", "试听提示音") \
  X(LANGUAGE,      "Language", "Idioma", "Idioma", "Langue", "Sprache", "语言") \
  X(RESET_CHOICES, "Reset choices", "Limpar escolhas", "Borrar elecciones", "Effacer les choix", "Auswahl löschen", "重置选择") \
  X(CLEARED_1,     "Per-meeting choices", "Escolhas por reunião", "Elecciones por reunión", "Choix par réunion", "Auswahl pro Termin", "已清除每个会议的") \
  X(CLEARED_2,     "cleared. Defaults apply", "apagadas. O padrão vale", "borradas. Se aplican los", "effacés. Les réglages par", "gelöscht. Es gelten", "单独选择，所有会议") \
  X(CLEARED_3,     "to every meeting again.", "de novo para todas.", "valores por defecto.", "défaut s'appliquent.", "wieder die Standards.", "恢复默认设置。") \
  X(FORGET_NETWORK,"Forget network?", "Esquecer rede?", "¿Olvidar red?", "Oublier le réseau ?", "Netz vergessen?", "忘记网络？") \
  X(FORGET,        "Forget", "Esquecer", "Olvidar", "Oublier", "Vergessen", "忘记") \
  X(IN_USE,        "in use", "em uso", "en uso", "utilisé", "aktiv", "使用中") \
  X(ADD_NET,       "+ Add network", "+ Adicionar rede", "+ Añadir red", "+ Ajouter un réseau", "+ Netz hinzufügen", "+ 添加网络") \
  X(ADD_NET_FULL,  "+ Add (replaces last)", "+ Adicionar (troca a última)", "+ Añadir (reemplaza la última)", "+ Ajouter (remplace le dernier)", "+ Hinzufügen (ersetzt letztes)", "+ 添加（替换最后一个）") \
  /* info */ \
  X(BATT_NONE,     "Battery: none (USB)", "Bateria: nenhuma (USB)", "Batería: ninguna (USB)", "Batterie : aucune (USB)", "Akku: keiner (USB)", "电池：无（USB）") \
  X(BATT_FMT,      "Battery: %.2f V, %d%%", "Bateria: %.2f V, %d%%", "Batería: %.2f V, %d%%", "Batterie : %.2f V, %d%%", "Akku: %.2f V, %d%%", "电池：%.2f V，%d%%") \
  X(LASTS_NOBATT,  "Lasts: no battery", "Dura: sem bateria", "Dura: sin batería", "Autonomie : sans batterie", "Laufzeit: kein Akku", "续航：无电池") \
  X(LASTS_CABLE,   "Lasts: on the cable", "Dura: no cabo", "Dura: en el cable", "Autonomie : sur câble", "Laufzeit: am Kabel", "续航：充电中") \
  X(LASTS_MEAS,    "Lasts: measuring...", "Dura: medindo...", "Dura: midiendo...", "Autonomie : mesure...", "Laufzeit: misst...", "续航：测量中...") \
  X(LASTS_MEAS_H,  "Lasts: measuring (%.0fh)", "Dura: medindo (%.0fh)", "Dura: midiendo (%.0fh)", "Autonomie : mesure (%.0fh)", "Laufzeit: misst (%.0fh)", "续航：测量中（%.0f 小时）") \
  X(LASTS_DAYS,    "Lasts: ~%.0f more days", "Dura: mais ~%.0f dias", "Dura: ~%.0f días más", "Autonomie : ~%.0f jours", "Laufzeit: ~%.0f Tage", "续航：约 %.0f 天") \
  X(LASTS_HOURS,   "Lasts: ~%.0f more hours", "Dura: mais ~%.0f horas", "Dura: ~%.0f horas más", "Autonomie : ~%.0f heures", "Laufzeit: ~%.0f Stunden", "续航：约 %.0f 小时") \
  X(LAST_SYNC,     "Last sync: %s %s", "Última sinc.: %s %s", "Última sinc.: %s %s", "Dernière synchro : %s %s", "Letzter Sync: %s %s", "上次同步：%s %s") \
  X(LAST_SYNC_NO,  "Last sync: never", "Última sinc.: nunca", "Última sinc.: nunca", "Dernière synchro : jamais", "Letzter Sync: nie", "上次同步：从未") \
  X(NEXT_SYNC,     "Next sync: %s %s", "Próxima sinc.: %s %s", "Próxima sinc.: %s %s", "Prochaine synchro : %s %s", "Nächster Sync: %s %s", "下次同步：%s %s") \
  X(MEETINGS_FMT,  "Meetings: %d, %d alert", "Reuniões: %d, %d avisam", "Reuniones: %d, %d avisan", "Réunions : %d, %d alertent", "Termine: %d, %d melden", "会议：%d 个，提醒 %d 个") \
  X(NO_ERRORS,     "No errors", "Sem erros", "Sin errores", "Aucune erreur", "Keine Fehler", "无错误") \
  X(SCALE_FMT,     "Scale %.2f-%.2f V, %lu wakes", "Escala %.2f-%.2f V, %lu ciclos", "Escala %.2f-%.2f V, %lu ciclos", "Échelle %.2f-%.2f V, %lu réveils", "Skala %.2f-%.2f V, %lu Starts", "%.2f-%.2f V，唤醒 %lu 次") \
  X(WIFI_FMT,      "Wi-Fi: %d saved, %s", "Wi-Fi: %d salvas, %s", "Wi-Fi: %d guardadas, %s", "Wi-Fi : %d enregistrés, %s", "WLAN: %d gespeichert, %s", "Wi-Fi：已存 %d 个，%s") \
  X(NONE_IN_USE,   "none in use", "nenhuma em uso", "ninguna en uso", "aucun utilisé", "keins aktiv", "未使用") \
  X(PRESS_ANY,     "Press any button", "Aperte qualquer botão", "Pulsa cualquier botón", "Appuie sur un bouton", "Beliebige Taste drücken", "按任意键") \
  /* errors shown on screen */ \
  X(E_BAD_LINK,    "Bad calendar link", "Link da agenda inválido", "Enlace de calendario inválido", "Lien d'agenda invalide", "Kalenderlink ungültig", "日历链接无效") \
  X(E_NO_NET_WIFI, "No internet on this Wi-Fi", "Sem internet neste Wi-Fi", "Sin internet en este Wi-Fi", "Pas d'internet sur ce Wi-Fi", "Kein Internet in diesem WLAN", "此 Wi-Fi 无法上网") \
  X(E_DNS,         "No internet (DNS)", "Sem internet (DNS)", "Sin internet (DNS)", "Pas d'internet (DNS)", "Kein Internet (DNS)", "无法上网（DNS）") \
  X(E_HTML,        "Got HTML: check access", "Veio HTML: confira o acesso", "Llegó HTML: revisa el acceso", "HTML reçu : vérifie l'accès", "HTML erhalten: Zugriff prüfen", "收到 HTML：请检查权限") \
  X(E_NO_LINK,     "No calendar link yet", "Sem link da agenda", "Sin enlace del calendario", "Pas de lien d'agenda", "Kein Kalenderlink", "尚无日历链接") \
  X(E_NO_WIFI,     "No Wi-Fi saved yet", "Nenhum Wi-Fi salvo", "Ningún Wi-Fi guardado", "Aucun Wi-Fi enregistré", "Kein WLAN gespeichert", "尚未保存 Wi-Fi") \
  X(E_WRONG_PASS,  "Wi-Fi: wrong password?", "Wi-Fi: senha errada?", "Wi-Fi: ¿contraseña incorrecta?", "Wi-Fi : mauvais mot de passe ?", "WLAN: falsches Passwort?", "Wi-Fi：密码错误？") \
  X(E_NONE_NEAR,   "No saved Wi-Fi nearby", "Nenhum Wi-Fi salvo por perto", "Ningún Wi-Fi guardado cerca", "Aucun Wi-Fi connu à portée", "Kein bekanntes WLAN in der Nähe", "附近没有已保存的 Wi-Fi") \
  X(E_NOT_FOUND,   "Network not found", "Rede não encontrada", "Red no encontrada", "Réseau introuvable", "Netz nicht gefunden", "未找到网络") \
  X(E_PASS,        "Wrong password?", "Senha errada?", "¿Contraseña incorrecta?", "Mauvais mot de passe ?", "Falsches Passwort?", "密码错误？") \
  /* Wi-Fi setup: badge screen */ \
  X(ADD_WIFI,      "Add Wi-Fi", "Novo Wi-Fi", "Añadir Wi-Fi", "Ajouter Wi-Fi", "WLAN hinzu", "添加 Wi-Fi") \
  X(LOOKING_1,     "Looking for nearby", "Procurando redes", "Buscando redes", "Recherche des réseaux", "Suche WLANs", "正在搜索") \
  X(LOOKING_2,     "networks...", "por perto...", "cercanas...", "à proximité...", "in der Nähe...", "附近的网络...") \
  X(SCAN_PHONE,    "Scan with your phone", "Escaneie com o celular", "Escanea con tu móvil", "Scanne avec ton téléphone", "Mit dem Handy scannen", "用手机扫描") \
  X(JOIN_HOTSPOT,  "to join %s", "e entre em %s", "y únete a %s", "et rejoins %s", "und %s beitreten", "加入 %s") \
  X(PHONE_JOINED,  "Phone connected!", "Celular conectado!", "¡Móvil conectado!", "Téléphone connecté !", "Handy verbunden!", "手机已连接！") \
  X(PAGE_OPENS,    "The page opens by itself.", "A página abre sozinha.", "La página se abre sola.", "La page s'ouvre seule.", "Die Seite öffnet sich.", "页面会自动打开。") \
  X(NOT_OPEN,      "If it doesn't, scan this", "Se não abrir, escaneie", "Si no se abre, escanea", "Sinon, scanne ce code", "Falls nicht: scannen", "没有打开？请扫描") \
  X(DATA_OFF_1,    "No page? Turn off", "Não abriu? Desligue", "¿No se abre? Apaga", "Rien ? Coupe les données", "Keine Seite? Mobile", "没有打开？请关闭") \
  X(DATA_OFF_2,    "mobile data and scan", "os dados móveis e escaneie", "los datos móviles y escanea", "mobiles, puis scanne", "Daten aus und scannen", "移动数据后再扫描") \
  X(OR_OPEN,       "or open %s", "ou abra %s", "o abre %s", "ou ouvre %s", "oder %s öffnen", "或打开 %s") \
  X(TESTING,       "Testing %s...", "Testando %s...", "Probando %s...", "Test de %s...", "Teste %s...", "正在测试 %s...") \
  X(CONNECTED_TO,  "Connected to %s", "Conectado a %s", "Conectado a %s", "Connecté à %s", "Verbunden mit %s", "已连接到 %s") \
  X(NO_JOIN,       "Couldn't connect", "Não conectou", "No se conectó", "Connexion échouée", "Keine Verbindung", "无法连接") \
  X(TRY_AGAIN,     "Try again", "Tentar de novo", "Reintentar", "Réessayer", "Nochmal", "重试") \
  X(KEEP_NET,      "Keep it saved", "Manter salva", "Dejar guardada", "Garder ce réseau", "Behalten", "仍然保留") \
  /* Wi-Fi setup: page on the phone */ \
  X(W_TITLE,       "Which <nobr>Wi-Fi</nobr> should I use?", "Qual <nobr>Wi-Fi</nobr> eu uso?", "¿Qué <nobr>Wi-Fi</nobr> uso?", "Quel <nobr>Wi-Fi</nobr> j’utilise ?", "Welches WLAN soll ich nehmen?", "我该用<nobr>哪个 Wi-Fi</nobr>？") \
  X(W_NETWORK,     "Network", "Rede", "Red", "Réseau", "Netzwerk", "网络") \
  X(W_NAME,        "Network name", "Nome da rede", "Nombre de la red", "Nom du réseau", "Name des Netzwerks", "网络名称") \
  X(W_OTHER,       "Another network", "Outra rede", "Otra red", "Autre réseau", "Anderes Netzwerk", "其他网络") \
  X(W_SHOW,        "Show password", "Mostrar senha", "Mostrar contraseña", "Afficher le mot de passe", "Passwort anzeigen", "显示密码") \
  X(W_PASSWORD,    "Password", "Senha", "Contraseña", "Mot de passe", "Passwort", "密码") \
  X(W_OPEN_NET,    "Empty if it has none", "Vazio se não tiver senha", "Vacío si no tiene", "Vide s’il n’y en a pas", "Leer, wenn es keins gibt", "没有密码请留空") \
  X(W_ASK_PASS,    "What’s the password?", "Qual é a senha?", "¿Cuál es la contraseña?", "Quel est le mot de passe ?", "Wie ist das Passwort?", "密码是什么？") \
  X(W_KEEP_PASS,   "Empty to use the saved one", "Vazio usa a senha salva", "Vacío para usar la guardada", "Vide pour garder l’actuel", "Leer: das gespeicherte gilt", "留空则使用已保存的密码") \
  X(W_NO_PASS,     "This network has no password.", "Essa rede não tem senha.", "Esta red no tiene contraseña.", "Ce réseau n’a pas de mot de passe.", "Dieses Netzwerk hat kein Passwort.", "这个网络没有密码。") \
  X(W_ASK_LINK,    "What’s your calendar link?", "Qual é o link da sua agenda?", "¿Cuál es el enlace de tu calendario?", "Quel est le lien de ton agenda ?", "Wie ist dein Kalenderlink?", "你的日历链接是什么？") \
  X(W_CAL_LINK,    "Calendar link", "Link da agenda", "Enlace del calendario", "Lien de l'agenda", "Kalenderlink", "日历链接") \
  X(W_OPTIONAL,    "(optional)", "(opcional)", "(opcional)", "(facultatif)", "(optional)", "（可选）") \
  X(W_KEEP_LINK,   "Leave empty to keep the current one", "Vazio mantém o atual", "Vacío para mantener el actual", "Vide pour garder l'actuel", "Leer lassen, um den aktuellen zu behalten", "留空则保留当前链接") \
  X(W_LINK_HINT,   "Apps Script web app URL ending in ?t=TOKEN", "URL do app da web do Apps Script terminando em ?t=TOKEN", "URL de la app web de Apps Script que termina en ?t=TOKEN", "URL de l'appli web Apps Script finissant par ?t=TOKEN", "URL der Apps-Script-Web-App, endet auf ?t=TOKEN", "以 ?t=TOKEN 结尾的 Apps Script 网页应用网址") \
  X(W_CONNECT,     "Connect", "Conectar", "Conectar", "Connecter", "Verbinden", "连接") \
  X(W_NEXT,        "Continue", "Continuar", "Continuar", "Continuer", "Weiter", "继续") \
  X(W_SKIP,        "Skip for now", "Pular por enquanto", "Omitir por ahora", "Passer pour l’instant", "Erst mal überspringen", "暂时跳过") \
  X(W_FOOTER,      "2.4 GHz networks only. Wi-Fi with a login page (hotels) or a username (corporate) won't work: use your phone's hotspot instead.", "Só redes de 2,4 GHz. Wi-Fi com página de login (hotéis) ou usuário (empresas) não funciona: use o roteador do celular.", "Solo redes de 2,4 GHz. Las Wi-Fi con página de acceso (hoteles) o usuario (empresas) no funcionan: usa el punto de acceso del móvil.", "Réseaux 2,4 GHz uniquement. Les Wi-Fi avec page de connexion (hôtels) ou identifiant (entreprises) ne marchent pas : utilise le partage de connexion du téléphone.", "Nur 2,4-GHz-Netze. WLANs mit Anmeldeseite (Hotels) oder Benutzername (Firmen) gehen nicht: nimm den Hotspot deines Handys.", "仅支持 2.4 GHz 网络。需要登录页面（酒店）或用户名（公司）的 Wi-Fi 无法使用，请改用手机热点。") \
  X(W_CHECK,       "Check the fields", "Confira os campos", "Revisa los campos", "Vérifie les champs", "Eingaben prüfen", "请检查输入") \
  X(W_CHECK_TEXT,  "The name must be 1-32 characters and the password 8-63 (or empty for an open network).", "O nome precisa ter de 1 a 32 caracteres e a senha de 8 a 63 (ou vazia para rede aberta).", "El nombre debe tener de 1 a 32 caracteres y la contraseña de 8 a 63 (o vacía si la red es abierta).", "Le nom doit faire 1 à 32 caractères et le mot de passe 8 à 63 (ou vide pour un réseau ouvert).", "Der Name braucht 1-32 Zeichen und das Passwort 8-63 (oder leer bei offenem Netz).", "名称须为 1-32 个字符，密码须为 8-63 个字符（开放网络可留空）。") \
  X(W_CHECK_LINK,  "Check the calendar link", "Confira o link da agenda", "Revisa el enlace del calendario", "Vérifie le lien de l'agenda", "Kalenderlink prüfen", "请检查日历链接") \
  X(W_LINK_START,  "It should start with https://script.google.com.", "Ele deve começar com https://script.google.com.", "Debe empezar por https://script.google.com.", "Il doit commencer par https://script.google.com.", "Er muss mit https://script.google.com beginnen.", "链接应以 https://script.google.com 开头。") \
  X(W_BACK,        "Back", "Voltar", "Volver", "Retour", "Zurück", "返回") \
  X(W_RECONNECT,   "You can reconnect your phone to your usual Wi-Fi.", "Você já pode voltar o celular para o seu Wi-Fi de sempre.", "Ya puedes volver a conectar el móvil a tu Wi-Fi habitual.", "Tu peux reconnecter ton téléphone à ton Wi-Fi habituel.", "Du kannst dein Handy wieder mit deinem WLAN verbinden.", "手机可以重新连接平常的 Wi-Fi 了。") \
  X(W_TESTING,     "Saved! I’m testing <b>%s</b>. Look at my screen.", "Salvo! Estou testando <b>%s</b>. Olhe a minha tela.", "¡Guardado! Estoy probando <b>%s</b>. Mira mi pantalla.", "Enregistré ! Je teste <b>%s</b>. Regarde mon écran.", "Gespeichert! Ich teste <b>%s</b>. Schau auf mein Display.", "已保存！我正在测试 <b>%s</b>，请看我的屏幕。")
// clang-format on

enum Str : uint16_t {
#define I18N_ENUM(id, ...) S_##id,
  I18N_STRINGS(I18N_ENUM)
#undef I18N_ENUM
  S_COUNT
};

const char *tr(Str s);                 // in the current language (cfg.lang)
const char *langName(uint8_t lang);    // each language in its own words
const char *dayName(int weekday);      // 0 = Sunday, short form
bool langIsCjk();                      // needs the Chinese fonts
