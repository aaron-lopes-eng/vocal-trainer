#include "Localization.h"
#include "VocalModels.h"
#include <unordered_map>
#include <string>

namespace vt
{

namespace
{

struct BilingualEntry
{
    const char* en;
    const char* pt;
};

const std::unordered_map<std::string, BilingualEntry>& getDictionary()
{
    static const std::unordered_map<std::string, BilingualEntry> dict = {
        // App & TopMeterBar
        { "app.title",              { "VOCAL TRAINER", "TREINADOR VOCAL" } },
        { "mode.free",              { "FREE SING", "CANTO LIVRE" } },
        { "mode.routine",           { "WARM-UP ROUTINE", "ROTINA DE AQUECIMENTO" } },
        { "mode.exercise",          { "SINGLE EXERCISE", "EXERCÍCIO ÚNICO" } },
        { "mode.song",              { "SONG PRACTICE", "PRÁTICA DE MÚSICA" } },
        { "mode.takePlayback",      { "TAKE PLAYBACK", "REPRODUZINDO TAKE" } },
        { "meter.listening",        { "Listening...", "Ouvindo..." } },
        { "meter.targetIntonation", { "TARGET INTONATION", "AFINAÇÃO ALVO" } },
        { "meter.tuningCents",      { "TUNING (CENTS)", "AFINAÇÃO (CENTS)" } },
        { "meter.micInputGate",     { "MIC INPUT & GATE", "ENTRADA MIC E GATE" } },
        { "meter.gatePrefix",       { "Gate: ", "Gate: " } },
        { "btn.customize",          { "Customize", "Personalizar" } },
        { "btn.backToTrainer",      { "Back to Trainer", "Voltar ao Treino" } },
        { "btn.audioIO",            { "Audio I/O", "Áudio I/O" } },
        { "lang.label",             { "LANGUAGE", "IDIOMA" } },
        { "lang.auto",              { "Auto", "Auto" } },
        { "lang.enUS",              { "English (US)", "English (US)" } },
        { "lang.ptBR",              { "Português (BR)", "Português (BR)" } },

        // RoutineSidebar
        { "tab.warmups",            { "Warm-Ups", "Aquecimentos" } },
        { "tab.exercises",          { "Exercises", "Exercícios" } },
        { "tab.studio",             { "Studio", "Estúdio" } },
        { "tab.songs",              { "Songs", "Músicas" } },
        { "tab.takes",              { "Takes", "Takes" } },
        { "tab.notes",              { "Notes", "Notas" } },
        { "tab.free",               { "Free Sing", "Canto Livre" } },
        { "hdr.warmups",            { "WARM-UP ROUTINES", "ROTINAS DE AQUECIMENTO" } },
        { "hdr.routineSteps",       { "ROUTINE STEPS", "ETAPAS DA ROTINA" } },
        { "hdr.allExercises",       { "ALL EXERCISES", "TODOS OS EXERCÍCIOS" } },
        { "btn.addCustom",          { "+ Custom Exercise / Routine", "+ Exercício / Rotina" } },
        { "meta.exercises",         { "exercises", "exercícios" } },
        { "meta.custom",            { "Custom", "Personalizado" } },

        // Song Practice & YouTube Importer
        { "song.dropHint",          { "Drop WAV/MP3/FLAC file or paste YouTube URL",
                                      "Arraste WAV/MP3/FLAC ou cole um link do YouTube" } },
        { "song.openFile",          { "Open Audio File...", "Abrir Áudio..." } },
        { "song.ytPlaceholder",     { "Paste YouTube link (youtube.com / youtu.be)...",
                                      "Cole o link do YouTube (youtube.com / youtu.be)..." } },
        { "song.ytImport",          { "Import YT", "Importar YT" } },
        { "song.play",              { "Play Song", "Tocar Música" } },
        { "song.pause",             { "Pause Song", "Pausar Música" } },
        { "song.stop",              { "Stop", "Parar" } },
        { "song.setA",              { "Set A", "Marcar A" } },
        { "song.setB",              { "Set B", "Marcar B" } },
        { "song.loopAB",            { "Loop A-B", "Loop A-B" } },
        { "song.clearAB",           { "Clear A-B", "Limpar A-B" } },
        { "song.mute",              { "Mute", "Mudo" } },
        { "song.muted",             { "Muted", "Mutado" } },
        { "song.recWithTrack",      { "Rec + Track", "Gravar c/ Base" } },
        { "song.openYt",            { "Open YT", "Abrir YT" } },
        { "song.dryWavHint",        { "Mic only -> WAV", "Só mic -> WAV" } },
        { "song.transpose",         { "Key (st)", "Tom (st)" } },
        { "song.speed",             { "Speed", "Veloc." } },
        { "song.volume",            { "Track Vol", "Vol. Base" } },
        { "song.scaleKey",          { "Scale Grid", "Escala" } },
        { "studio.trackControls",   { "TRACK CONTROLS", "CONTROLES DA BASE" } },
        { "song.scaleOff",          { "Off", "Desligado" } },
        { "song.major",             { "Major", "Maior" } },
        { "song.minor",             { "Minor", "Menor" } },
        { "song.savedList",         { "SAVED SONGS", "MÚSICAS SALVAS" } },
        { "song.remove",            { "Remove", "Remover" } },
        { "song.noSongLoaded",      { "No backing track loaded — drop an audio file or paste a YouTube link",
                                      "Nenhuma base carregada — arraste um áudio ou cole um link do YouTube" } },
        { "yt.invalidUrl",          { "Please enter a valid YouTube video URL.",
                                      "Insira um link válido de vídeo do YouTube." } },
        { "yt.loadedCache",         { "Loaded cached YouTube track.",
                                      "Faixa do YouTube carregada do cache." } },
        { "yt.missingYtDlp",        { "yt-dlp not found. Install via: winget install yt-dlp.yt-dlp",
                                      "yt-dlp não encontrado. Instale com: winget install yt-dlp.yt-dlp" } },
        { "yt.fetchingInfo",        { "Fetching YouTube info...", "Buscando informações do YouTube..." } },
        { "yt.downloading",         { "Downloading audio:", "Baixando áudio:" } },
        { "yt.cancelled",           { "YouTube import cancelled.", "Importação do YouTube cancelada." } },
        { "yt.launchFailed",        { "Failed to launch yt-dlp process.", "Falha ao iniciar o yt-dlp." } },
        { "yt.downloadFailed",      { "YouTube download failed:", "Falha ao baixar do YouTube:" } },

        // Takes & Vocal Metrics
        { "ctrl.rec",               { "Rec", "Gravar" } },
        { "ctrl.stopRec",           { "Stop Rec", "Parar Grav." } },
        { "takes.header",           { "RECORDED TAKES", "TAKES GRAVADOS" } },
        { "takes.play",             { "Play Take", "Ouvir Take" } },
        { "takes.stop",             { "Stop Take", "Parar Take" } },
        { "takes.withBacking",      { "With Backing", "Com Base" } },
        { "takes.ghost",            { "Ghost Overlay", "Sobreposição" } },
        { "takes.openFolder",       { "Open Folder", "Abrir Pasta" } },
        { "takes.delete",           { "Delete", "Excluir" } },
        { "takes.notesHeader",      { "LESSON NOTES & HOMEWORK", "NOTAS DA AULA E TAREFAS" } },
        { "takes.notesPlaceholder", { "Write teacher cues, range goals, or song notes here...",
                                      "Anote dicas do professor, metas de extensão ou observações..." } },
        { "metrics.inTune",         { "In Tune", "Afinado" } },
        { "metrics.bias",           { "Bias", "Desvio" } },
        { "metrics.vib",            { "Vib", "Vib" } },
        { "metrics.reset",          { "Reset", "Zerar" } },
        { "free.info", {
            "Free Sing Mode\n\n"
            "• Sing freely and inspect your continuous pitch curve, vibrato, and tuning accuracy.\n\n"
            "• Click or drag the piano strip on the left to play instant reference notes.\n\n"
            "• Drag the canvas or use scrollbars/wheel (Shift+Wheel for horizontal, Ctrl+Wheel to zoom) to scroll in any direction.",
            "Modo Canto Livre\n\n"
            "• Cante livremente e acompanhe sua curva de afinação, vibrato e estabilidade em tempo real.\n\n"
            "• Clique ou arraste o teclado à esquerda para ouvir notas de referência.\n\n"
            "• Arraste o gráfico ou use as barras/roda do mouse (Shift+Roda na horizontal, Ctrl+Roda para zoom) para rolar em qualquer direção."
        } },

        // PitchGraphComponent
        { "graph.freeBanner",       { "Free Practice  ·  Drag canvas to pan  ·  Click piano for reference",
                                      "Prática Livre  ·  Arraste para mover  ·  Clique no piano para referência" } },
        { "graph.followLive",       { "Follow Live", "Voltar ao Vivo" } },
        { "graph.clearRoll",        { "Clear Roll", "Limpar" } },
        { "graph.pinnedTake",       { "Pinned Take (click roll to play from spot)", "Take Fixado (clique no gráfico para tocar dali)" } },
        { "graph.now",              { "NOW", "AGORA" } },
        { "graph.key",              { "Key", "Tom" } },
        { "graph.exShort",          { "Ex", "Ex" } },
        { "graph.sing",             { "Sing", "Cante" } },
        { "graph.low",              { "LOW", "GRAVE" } },
        { "graph.high",             { "HIGH", "AGUDO" } },
        { "graph.completed",        { "Routine complete! Press Space to restart or pick another warm-up.",
                                      "Rotina concluída! Pressione Espaço para reiniciar ou escolha outro aquecimento." } },

        // ControlDeck
        { "ctrl.play",              { "Play (Space)", "Tocar (Espaço)" } },
        { "ctrl.pause",             { "Pause (Space)", "Pausar (Espaço)" } },
        { "ctrl.stop",              { "Stop", "Parar" } },
        { "ctrl.repeatKey",         { "Repeat Key (R)", "Repetir Tom (R)" } },
        { "ctrl.keyDown",           { "Key -", "Tom -" } },
        { "ctrl.keyUp",             { "Key +", "Tom +" } },
        { "ctrl.prevEx",            { "< Ex", "< Ex" } },
        { "ctrl.nextEx",            { "Ex >", "Ex >" } },
        { "ctrl.loop",              { "Loop", "Repetir" } },
        { "ctrl.bpm",               { "BPM", "BPM" } },
        { "ctrl.freeMode",          { "Free Mode", "Modo Livre" } },
        { "ctrl.voice",             { "Voice", "Voz" } },
        { "ctrl.range",             { "Range", "Ext." } },
        { "ctrl.bridge",            { "P1/P2", "P1/P2" } },
        { "ctrl.piano",             { "Piano", "Piano" } },
        { "ctrl.mic",               { "Mic", "Mic" } },
        { "ctrl.gate",              { "Gate", "Gate" } },
        { "ctrl.monitor",           { "Monitor", "Monitor" } },
        { "ctrl.inLR",              { "In: L+R", "Ent: L+R" } },
        { "ctrl.inCh1",             { "In: Ch 1", "Ent: Can 1" } },
        { "ctrl.inCh2",             { "In: Ch 2", "Ent: Can 2" } },

        // Voice Types
        { "voice.Bass",             { "Bass", "Baixo" } },
        { "voice.Baritone",         { "Baritone", "Barítono" } },
        { "voice.Baritone / Tenor", { "Baritone / Tenor", "Barítono / Tenor" } },
        { "voice.Tenor",            { "Tenor", "Tenor" } },
        { "voice.Alto / Mezzo",     { "Alto / Mezzo", "Contralto / Mezzo" } },
        { "voice.Soprano",          { "Soprano", "Soprano" } },
        { "voice.Custom",           { "Custom", "Personalizado" } },

        // ExerciseEditorComponent
        { "ed.tabExercises",        { "Exercises", "Exercícios" } },
        { "ed.tabRoutines",         { "Routines", "Rotinas" } },
        { "ed.done",                { "Done (Esc)", "Fechar (Esc)" } },
        { "ed.new",                 { "+ New", "+ Novo" } },
        { "ed.duplicate",           { "Duplicate", "Duplicar" } },
        { "ed.delete",              { "Delete", "Excluir" } },
        { "ed.exName",              { "Exercise Name", "Nome do Exercício" } },
        { "ed.exCue",               { "Syllable / Sound Cue", "Sílaba / Som Guia" } },
        { "ed.exTip",               { "Technique Tip / Lesson Note", "Dica Técnica / Nota da Aula" } },
        { "ed.exPattern",           { "Note Pattern (semitones from root, e.g. 0, 2, 4, 5, 7, 5, 4, 2, 0)",
                                      "Padrão de Notas (semitons a partir da tônica, ex.: 0, 2, 4, 5, 7, 5, 4, 2, 0)" } },
        { "ed.preset5Tone",         { "5-Tone", "5 Notas" } },
        { "ed.presetOctArp",        { "Octave Arp", "Arp. Oitava" } },
        { "ed.preset10thArp",       { "10th Arp", "Arp. 10ª" } },
        { "ed.presetDesc5",         { "Desc 5-Tone", "5 Desc." } },
        { "ed.presetSiren",         { "Siren", "Sirene" } },
        { "ed.presetHold",          { "Hold", "Sustentar" } },
        { "ed.defaultBpm",          { "Default BPM", "BPM Padrão" } },
        { "ed.noteBeats",           { "Note Beats", "Tempos/Nota" } },
        { "ed.progression",         { "Progression", "Progressão" } },
        { "ed.progUpDown",          { "Up & Down", "Sobe e Desce" } },
        { "ed.progAsc",             { "Ascending Only", "Apenas Subindo" } },
        { "ed.progDesc",            { "Descending Only", "Apenas Descendo" } },
        { "ed.progSingle",          { "Single Key", "Tom Único" } },
        { "ed.rangeTrim",           { "Range Trim (Low / High semitones)", "Recorte de Extensão (Grave / Agudo)" } },
        { "ed.chordCue",            { "Play Root Chord Cue", "Tocar Acorde de Referência" } },
        { "ed.glide",               { "Glide (Siren)", "Glissando (Sirene)" } },
        { "ed.staccato",            { "Staccato", "Staccato" } },
        { "ed.saveExercise",        { "Save Exercise", "Salvar Exercício" } },
        { "ed.rName",               { "Routine Name", "Nome da Rotina" } },
        { "ed.rDesc",               { "Description", "Descrição" } },
        { "ed.addStep",             { "+ Add Step", "+ Adicionar" } },
        { "ed.moveUp",              { "Move Up", "Subir" } },
        { "ed.moveDown",            { "Move Down", "Descer" } },
        { "ed.remove",              { "Remove", "Remover" } },
        { "ed.saveRoutine",         { "Save Routine", "Salvar Rotina" } },
        { "ed.estRuntime",          { "Estimated Runtime: ~", "Duração Estimada: ~" } },
        { "ed.newExDefaultName",    { "New Lesson Exercise", "Novo Exercício de Aula" } },
        { "ed.newExDefaultTip",     { "Enter your teacher's cue here.", "Escreva aqui a dica do seu professor." } },
        { "ed.newRoutineDefault",   { "My Custom Warm-Up", "Meu Aquecimento Personalizado" } },
        { "ed.newRoutineDesc",      { "Custom routine from singing lessons.", "Rotina personalizada das aulas de canto." } },
        { "ed.statusCreatedEx",     { "Created new custom exercise.", "Novo exercício personalizado criado." } },
        { "ed.statusDupEx",         { "Duplicated exercise.", "Exercício duplicado." } },
        { "ed.statusDelEx",         { "Deleted custom exercise.", "Exercício personalizado excluído." } },
        { "ed.statusSavedEx",       { "Saved exercise.", "Exercício salvo." } },
        { "ed.statusCreatedR",      { "Created new custom routine.", "Nova rotina personalizada criada." } },
        { "ed.statusDupR",          { "Duplicated routine.", "Rotina duplicada." } },
        { "ed.statusDelR",          { "Deleted custom routine.", "Rotina personalizada excluída." } },
        { "ed.statusSavedR",        { "Saved routine.", "Rotina salva." } },
        { "ed.copySuffix",          { " (Copy)", " (Cópia)" } },

        // Built-in Routines (5 / 10 / 15 / 20 min)
        { "routine.routine_5min.name",  { "5 Min — Quick Warm-Up", "5 Min — Aquecimento Rápido" } },
        { "routine.routine_5min.desc",  { "Fast progressive wake-up: Hum, Lip Trill, Mum resonance, and open vowel agility.",
                                          "Ativação rápida progressiva: Hum, vibração labial, ressonância com Mum e vogal aberta." } },
        { "routine.routine_10min.name", { "10 Min — Daily Warm-Up", "10 Min — Aquecimento Diário" } },
        { "routine.routine_10min.desc", { "Balanced daily warm-up (default): Hum, Lip Trills, Mum bridge work, open vowels, and agility.",
                                          "Aquecimento diário equilibrado (padrão): Hum, vibração labial, ponte com Mum, vogais abertas e agilidade." } },
        { "routine.routine_15min.name", { "15 Min — Full Warm-Up", "15 Min — Aquecimento Completo" } },
        { "routine.routine_15min.desc", { "Comprehensive warm-up adding Hum-to-Vowel, descending 'Yah', and 'Goog' bridge arpeggios.",
                                          "Aquecimento completo adicionando Hum-para-Vogal, 'Yah' descendente e arpejos de ponte com 'Goog'." } },
        { "routine.routine_20min.name", { "20 Min — Extended Warm-Up", "20 Min — Aquecimento Estendido" } },
        { "routine.routine_20min.desc", { "Full vocal conditioning with sirens, staccato precision, and sustained vowel stability.",
                                          "Condicionamento vocal completo com sirenes, precisão em staccato e sustentação de vogais." } },

        // Built-in Exercises
        { "ex.ex_hum_5tone.name",       { "Gentle Hum (5-Tone)", "Bocca Chiusa / Hum Suave (5 Notas)" } },
        { "ex.ex_hum_5tone.cue",        { "Hum (Mmm)", "Hum (Mmm)" } },
        { "ex.ex_hum_5tone.tip",        { "Keep lips lightly closed, jaw relaxed, feel gentle buzz in the mask.",
                                          "Lábios levemente fechados, mandíbula solta, sinta a vibração suave na máscara." } },

        { "ex.ex_hum_to_ah.name",       { "Hum to Vowel (Mmm-Ah)", "Hum para Vogal (Mmm-Ah)" } },
        { "ex.ex_hum_to_ah.cue",        { "Mmm → Ah", "Mmm → Ah" } },
        { "ex.ex_hum_to_ah.tip",        { "Start on a resonant hum, then drop your jaw smoothly into an open 'Ah'.",
                                          "Comece no hum ressonante e solte a mandíbula suavemente para um 'Ah' aberto." } },

        { "ex.ex_lip_trill_5tone.name", { "Lip Trill (5-Tone)", "Vibração Labial (5 Notas)" } },
        { "ex.ex_lip_trill_5tone.cue",  { "Lip Trill (Brr)", "Vibração Labial (Brr)" } },
        { "ex.ex_lip_trill_5tone.tip",  { "Steady, balanced airflow — keep cheeks soft and avoid pushing volume.",
                                          "Fluxo de ar constante e equilibrado — bochechas relaxadas, sem empurrar volume." } },

        { "ex.ex_lip_trill_octave.name",{ "Lip Trill (Octave Arpeggio)", "Vibração Labial (Arpejo Oitava)" } },
        { "ex.ex_lip_trill_octave.cue", { "Lip Trill (Brr)", "Vibração Labial (Brr)" } },
        { "ex.ex_lip_trill_octave.tip", { "Glide smoothly across your bridge without adding throat squeeze.",
                                          "Atravesse sua passagem suavemente sem apertar a garganta." } },

        { "ex.ex_yah_desc.name",        { "Descending 'Yah' Scale", "Escala Descendente 'Yah'" } },
        { "ex.ex_yah_desc.cue",         { "Yah", "Yah" } },
        { "ex.ex_yah_desc.tip",         { "Start light on the top note, release jaw tension as you descend.",
                                          "Comece leve na nota aguda e relaxe a mandíbula ao descer." } },

        { "ex.ex_mum_octave.name",      { "'Mum' Resonance (Octave)", "Ressonância 'Mum' (Oitava)" } },
        { "ex.ex_mum_octave.cue",       { "Mum", "Mum" } },
        { "ex.ex_mum_octave.tip",       { "Keep the 'M' forward on the lips, drop jaw loosely into a relaxed 'uh'.",
                                          "Mantenha o 'M' projetado nos lábios e solte a mandíbula num 'â' relaxado." } },

        { "ex.ex_goog_bridge.name",     { "'Goog' Bridge Arpeggio", "Arpejo de Ponte 'Goog'" } },
        { "ex.ex_goog_bridge.cue",      { "Goog", "Goog" } },
        { "ex.ex_goog_bridge.tip",      { "Firm, clean 'G' onset; lift soft palate and let chest blend into mix.",
                                          "Ataque limpo no 'G'; eleve o palato mole e deixe o peito misturar na voz mista." } },

        { "ex.ex_ah_open_5tone.name",   { "Open Vowel 'Ah / Eh' (5-Tone)", "Vogal Aberta 'Ah / Eh' (5 Notas)" } },
        { "ex.ex_ah_open_5tone.cue",    { "Ah / Eh", "Ah / Eh" } },
        { "ex.ex_ah_open_5tone.tip",    { "Tall, open vocal tract — keep intonation centered without spreading wide.",
                                          "Trato vocal vertical e aberto — mantenha a afinação centrada sem abrir demais para os lados." } },

        { "ex.ex_gee_nay_agility.name", { "'Gee / Nay' Agility Scale", "Agilidade 'Gee / Nay'" } },
        { "ex.ex_gee_nay_agility.cue",  { "Gee / Nay", "Gui / Nei" } },
        { "ex.ex_gee_nay_agility.tip",  { "Crisp vocal fold closure; stay light and articulate every pitch cleanly.",
                                          "Fechamento firme e leve das pregas vocais; articule cada nota com precisão." } },

        { "ex.ex_octave_siren.name",    { "Octave Siren (Glide)", "Sirene de Oitava (Glissando)" } },
        { "ex.ex_octave_siren.cue",     { "Ooh / Ng (Slide)", "Uu / Ng (Deslize)" } },
        { "ex.ex_octave_siren.tip",     { "Slide continuously between root and octave — iron out any register flip.",
                                          "Deslize continuamente entre a tônica e a oitava — suavize qualquer quebra de registro." } },

        { "ex.ex_staccato_ha.name",     { "Staccato 'Ha' Precision", "Precisão em Staccato 'Ha'" } },
        { "ex.ex_staccato_ha.cue",      { "Ha - Ha - Ha", "Ha - Ha - Ha" } },
        { "ex.ex_staccato_ha.tip",      { "Bounce from the diaphragm with clean, instant pitch accuracy on each note.",
                                          "Impulso leve do diafragma com afinação limpa e imediata em cada nota." } },

        { "ex.ex_vowel_sustain.name",   { "Open Vowel Sustain (5th Hold)", "Vogal Sustentada (Segurar a 5ª)" } },
        { "ex.ex_vowel_sustain.cue",    { "Ah (Hold 5th)", "Ah (Segura 5ª)" } },
        { "ex.ex_vowel_sustain.tip",    { "Lock pitch steady in the green zone on the held 5th; let natural vibrato bloom.",
                                          "Mantenha a nota firme na zona verde ao segurar a 5ª; deixe o vibrato natural fluir." } },

        { "ex.ex_pitch_hold.name",      { "Sustained Pitch Hold (Intonation)", "Nota Sustentada (Afinação)" } },
        { "ex.ex_pitch_hold.cue",       { "Ooh / Ah", "Uu / Ah" } },
        { "ex.ex_pitch_hold.tip",       { "Attack cleanly without scooping and hold dead-center for 4 full beats.",
                                          "Ataque direto na nota sem escorregar e segure no centro por 4 tempos." } },

        { "ex.ex_intervals.name",       { "Interval Accuracy (3rd - 5th - 8th)", "Precisão de Intervalos (3ª - 5ª - 8ª)" } },
        { "ex.ex_intervals.cue",        { "La / Nee", "Lá / Ni" } },
        { "ex.ex_intervals.tip",        { "Hear each target note mentally before jumping — avoid sliding into the top note.",
                                          "Ouça mentalmente a nota alvo antes do salto — evite escorregar até o agudo." } }
    };
    return dict;
}

} // namespace

Localization& Localization::get()
{
    static Localization instance;
    return instance;
}

Localization::Localization()
{
    setLanguagePreference(Language::Auto);
}

Language Localization::detectSystemLanguage()
{
    const auto userLang = juce::SystemStats::getUserLanguage().trim().toLowerCase();
    if (userLang.startsWith("pt"))
        return Language::PtBR;
    return Language::EnUS;
}

void Localization::setLanguagePreference(Language pref)
{
    preference = pref;
    activeLanguage = (pref == Language::Auto) ? detectSystemLanguage() : pref;
}

juce::String Localization::text(const char* key) const
{
    if (key == nullptr)
        return {};

    const auto& dict = getDictionary();
    const auto it = dict.find(key);
    if (it == dict.end())
        return u8(key);

    return u8(activeLanguage == Language::PtBR ? it->second.pt : it->second.en);
}

juce::String Localization::formatRoutineMeta(double estSeconds, size_t stepCount, bool isBuiltIn) const
{
    juce::String meta = "~" + formatDuration(estSeconds) + u8("  ·  ")
                        + juce::String(stepCount) + " " + text("meta.exercises");
    if (!isBuiltIn)
        meta += u8("  ·  ") + text("meta.custom");
    return meta;
}

juce::String Localization::languageToCode(Language lang)
{
    switch (lang)
    {
        case Language::EnUS: return "en-US";
        case Language::PtBR: return "pt-BR";
        case Language::Auto:
        default:             return "auto";
    }
}

Language Localization::languageFromCode(const juce::String& code)
{
    const auto c = code.trim().toLowerCase();
    if (c == "pt-br" || c == "pt_br" || c == "pt")
        return Language::PtBR;
    if (c == "en-us" || c == "en_us" || c == "en")
        return Language::EnUS;
    return Language::Auto;
}

} // namespace vt
