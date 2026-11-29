// =============================================================================
// Testes unitários da lógica de controle (executar com: pio test -e native)
// =============================================================================
#include <math.h>
#include <unity.h>

#include "controle.h"

using namespace avi;

static uint16_t hm(int h, int m) { return (uint16_t)(h * 60 + m); }

void setUp() {}
void tearDown() {}

// ----------------------------------------------------------------------------
// Faixas por semana e semana do lote
// ----------------------------------------------------------------------------
void test_faixas_por_semana() {
  const float esperado[6][2] = {{32, 35}, {29, 32}, {26, 29}, {23, 26}, {20, 23}, {19, 21}};
  for (uint8_t s = 1; s <= 6; s++) {
    Faixa f = faixaFrango(s);
    TEST_ASSERT_EQUAL_FLOAT(esperado[s - 1][0], f.min);
    TEST_ASSERT_EQUAL_FLOAT(esperado[s - 1][1], f.max);
  }
  // Fora do intervalo: limita em 1..6
  TEST_ASSERT_EQUAL_FLOAT(32, faixaFrango(0).min);
  TEST_ASSERT_EQUAL_FLOAT(19, faixaFrango(9).min);
}

void test_faixa_poedeira_usa_limites_do_usuario() {
  ConfigControle c = configPadrao();
  c.fase = Fase::POEDEIRA;
  c.faixaPoedeira = {18.5f, 27.0f};
  Faixa f = faixaAlvo(c, 3);
  TEST_ASSERT_EQUAL_FLOAT(18.5f, f.min);
  TEST_ASSERT_EQUAL_FLOAT(27.0f, f.max);
}

void test_fase_cria_pintinhas_de_postura() {
  ConfigControle c = configPadrao();
  c.fase = Fase::CRIA;
  // Temperatura: mesma curva semanal da Tabela 1
  TEST_ASSERT_EQUAL_FLOAT(32.0f, faixaAlvo(c, 1).min);
  TEST_ASSERT_EQUAL_FLOAT(35.0f, faixaAlvo(c, 1).max);
  TEST_ASSERT_EQUAL_FLOAT(26.0f, faixaAlvo(c, 3).min);
  TEST_ASSERT_EQUAL_FLOAT(19.0f, faixaAlvo(c, 6).min);
  // Horário próprio: semana 1 e semanas 2 a 6
  TEST_ASSERT_EQUAL_UINT16(hm(1, 0), horarioAtivo(c, 1).liga);
  TEST_ASSERT_EQUAL_UINT16(hm(23, 0), horarioAtivo(c, 1).desliga);
  TEST_ASSERT_EQUAL_UINT16(hm(5, 0), horarioAtivo(c, 2).liga);
  TEST_ASSERT_EQUAL_UINT16(hm(19, 0), horarioAtivo(c, 6).desliga);
  // Não mistura com os horários do frango
  c.horarios[HOR_CRIA_SEM2_6] = {hm(6, 0), hm(18, 0)};
  TEST_ASSERT_EQUAL_UINT16(hm(6, 0), horarioAtivo(c, 4).liga);
  c.fase = Fase::FRANGO;
  TEST_ASSERT_EQUAL_UINT16(hm(4, 0), horarioAtivo(c, 4).liga);
  // Textos e validação
  Fase f;
  TEST_ASSERT_TRUE(faseDeTexto("CRIA", f));
  TEST_ASSERT_EQUAL(Fase::CRIA, f);
  TEST_ASSERT_EQUAL_STRING("CRIA", nomeFase(Fase::CRIA));
  c.fase = Fase::CRIA;
  TEST_ASSERT_NULL(validarConfig(c));
  c.horarios[HOR_CRIA_SEM1] = {hm(7, 0), hm(7, 0)};
  TEST_ASSERT_NOT_NULL(validarConfig(c));
}

void test_semana_avanca_pela_data_de_alojamento() {
  const int32_t aloj = diasDesdeEpoch(2026, 11, 1);
  TEST_ASSERT_EQUAL_UINT8(1, semanaDoLote(aloj, aloj, 0));
  TEST_ASSERT_EQUAL_UINT8(1, semanaDoLote(aloj + 6, aloj, 0));
  TEST_ASSERT_EQUAL_UINT8(2, semanaDoLote(aloj + 7, aloj, 0));
  TEST_ASSERT_EQUAL_UINT8(6, semanaDoLote(aloj + 35, aloj, 0));
  TEST_ASSERT_EQUAL_UINT8(6, semanaDoLote(aloj + 200, aloj, 0));
  TEST_ASSERT_EQUAL_UINT8(1, semanaDoLote(aloj - 3, aloj, 0));  // data futura
  // Semana fixa manualmente
  TEST_ASSERT_EQUAL_UINT8(4, semanaDoLote(aloj, aloj, 4));
}

void test_datas() {
  TEST_ASSERT_EQUAL_INT32(0, diasDesdeEpoch(1970, 1, 1));
  int32_t d;
  TEST_ASSERT_TRUE(lerDataIso("2026-11-27", d));
  char buf[11];
  formatarDataIso(d, buf);
  TEST_ASSERT_EQUAL_STRING("2026-11-27", buf);
  TEST_ASSERT_TRUE(lerDataIso("2028-02-29", d));   // bissexto
  TEST_ASSERT_FALSE(lerDataIso("2027-02-29", d));
  TEST_ASSERT_FALSE(lerDataIso("2026-13-01", d));
  TEST_ASSERT_FALSE(lerDataIso("26-11-2026", d));
}

// ----------------------------------------------------------------------------
// Programa de luz
// ----------------------------------------------------------------------------
void test_horario_normal() {
  Horario h{hm(4, 0), hm(22, 0)};
  TEST_ASSERT_FALSE(dentroDoHorario(hm(3, 59), h));
  TEST_ASSERT_TRUE(dentroDoHorario(hm(4, 0), h));
  TEST_ASSERT_TRUE(dentroDoHorario(hm(21, 59), h));
  TEST_ASSERT_FALSE(dentroDoHorario(hm(22, 0), h));
}

void test_horario_passando_da_meia_noite() {
  Horario h{hm(18, 0), hm(6, 0)};
  TEST_ASSERT_TRUE(dentroDoHorario(hm(18, 0), h));
  TEST_ASSERT_TRUE(dentroDoHorario(hm(23, 59), h));
  TEST_ASSERT_TRUE(dentroDoHorario(hm(0, 0), h));
  TEST_ASSERT_TRUE(dentroDoHorario(hm(5, 59), h));
  TEST_ASSERT_FALSE(dentroDoHorario(hm(6, 0), h));
  TEST_ASSERT_FALSE(dentroDoHorario(hm(12, 0), h));

  // Transição: 18:00-18:29 e 05:30-05:59 QUENTE; resto FRIA
  TEST_ASSERT_EQUAL(Saida::QUENTE, saidaHorario(hm(18, 0), h, 30));
  TEST_ASSERT_EQUAL(Saida::QUENTE, saidaHorario(hm(18, 29), h, 30));
  TEST_ASSERT_EQUAL(Saida::FRIA, saidaHorario(hm(18, 30), h, 30));
  TEST_ASSERT_EQUAL(Saida::FRIA, saidaHorario(hm(0, 10), h, 30));
  TEST_ASSERT_EQUAL(Saida::FRIA, saidaHorario(hm(5, 29), h, 30));
  TEST_ASSERT_EQUAL(Saida::QUENTE, saidaHorario(hm(5, 30), h, 30));
  TEST_ASSERT_EQUAL(Saida::QUENTE, saidaHorario(hm(5, 59), h, 30));
  TEST_ASSERT_EQUAL(Saida::DESLIGADA, saidaHorario(hm(6, 0), h, 30));
}

void test_transicao_frango_semana1() {
  ConfigControle c = configPadrao();
  Horario h = horarioAtivo(c, 1);  // 00:30 - 23:30
  TEST_ASSERT_EQUAL(Saida::DESLIGADA, saidaHorario(hm(0, 29), h, 30));
  TEST_ASSERT_EQUAL(Saida::QUENTE, saidaHorario(hm(0, 30), h, 30));
  TEST_ASSERT_EQUAL(Saida::QUENTE, saidaHorario(hm(0, 59), h, 30));
  TEST_ASSERT_EQUAL(Saida::FRIA, saidaHorario(hm(1, 0), h, 30));
  TEST_ASSERT_EQUAL(Saida::FRIA, saidaHorario(hm(22, 59), h, 30));
  TEST_ASSERT_EQUAL(Saida::QUENTE, saidaHorario(hm(23, 0), h, 30));
  TEST_ASSERT_EQUAL(Saida::DESLIGADA, saidaHorario(hm(23, 30), h, 30));
  // Semanas 2-6 e poedeira usam outros horários
  TEST_ASSERT_EQUAL_UINT16(hm(4, 0), horarioAtivo(c, 3).liga);
  TEST_ASSERT_EQUAL_UINT16(hm(22, 0), horarioAtivo(c, 3).desliga);
  c.fase = Fase::POEDEIRA;
  TEST_ASSERT_EQUAL_UINT16(hm(20, 0), horarioAtivo(c, 1).desliga);
}

void test_transicao_zero_e_editavel() {
  Horario h{hm(4, 0), hm(22, 0)};
  TEST_ASSERT_EQUAL(Saida::FRIA, saidaHorario(hm(4, 0), h, 0));
  TEST_ASSERT_EQUAL(Saida::FRIA, saidaHorario(hm(21, 59), h, 0));
  TEST_ASSERT_EQUAL(Saida::QUENTE, saidaHorario(hm(4, 44), h, 45));
  TEST_ASSERT_EQUAL(Saida::FRIA, saidaHorario(hm(4, 45), h, 45));
}

// ----------------------------------------------------------------------------
// Regra 24 h com histerese
// ----------------------------------------------------------------------------
static EntradaAuto entradaBase(float temp, EstadoTermico anterior, uint16_t minuto) {
  EntradaAuto e{};
  e.horaValida = true;
  e.minuto = minuto;
  e.horario = {hm(4, 0), hm(22, 0)};
  e.transicaoMin = 30;
  e.luz24h = true;
  e.tempValida = true;
  e.temp = temp;
  e.faixa = {26.0f, 29.0f};  // semana 3
  e.histerese = 2.0f;
  e.estadoAnterior = anterior;
  return e;
}

void test_24h_abaixo_da_faixa_quente_acima_fria() {
  DecisaoAuto d = decidirAutomatico(entradaBase(24.0f, EstadoTermico::NORMAL, hm(12, 0)));
  TEST_ASSERT_EQUAL(Saida::QUENTE, d.saida);
  TEST_ASSERT_EQUAL(EstadoTermico::AQUECENDO, d.estado);
  TEST_ASSERT_EQUAL(Motivo::AQUECENDO, d.motivo);

  d = decidirAutomatico(entradaBase(31.0f, EstadoTermico::NORMAL, hm(12, 0)));
  TEST_ASSERT_EQUAL(Saida::FRIA, d.saida);
  TEST_ASSERT_EQUAL(EstadoTermico::ESFRIANDO, d.estado);
}

void test_24h_histerese_aquecendo() {
  // Faixa 26-29, H=2 -> sai de AQUECENDO em >= min(29, 28) = 28
  DecisaoAuto d = decidirAutomatico(entradaBase(27.0f, EstadoTermico::AQUECENDO, hm(12, 0)));
  TEST_ASSERT_EQUAL(EstadoTermico::AQUECENDO, d.estado);  // já dentro da faixa, mas < 28
  TEST_ASSERT_EQUAL(Saida::QUENTE, d.saida);
  d = decidirAutomatico(entradaBase(27.99f, EstadoTermico::AQUECENDO, hm(12, 0)));
  TEST_ASSERT_EQUAL(EstadoTermico::AQUECENDO, d.estado);
  d = decidirAutomatico(entradaBase(28.0f, EstadoTermico::AQUECENDO, hm(12, 0)));
  TEST_ASSERT_EQUAL(EstadoTermico::NORMAL, d.estado);
  TEST_ASSERT_EQUAL(Saida::FRIA, d.saida);  // 12:00 dentro do horário -> FRIA
}

void test_24h_histerese_esfriando() {
  // Sai de ESFRIANDO em <= max(26, 27) = 27
  DecisaoAuto d = decidirAutomatico(entradaBase(28.0f, EstadoTermico::ESFRIANDO, hm(12, 0)));
  TEST_ASSERT_EQUAL(EstadoTermico::ESFRIANDO, d.estado);
  TEST_ASSERT_EQUAL(Saida::FRIA, d.saida);
  d = decidirAutomatico(entradaBase(27.0f, EstadoTermico::ESFRIANDO, hm(4, 10)));
  TEST_ASSERT_EQUAL(EstadoTermico::NORMAL, d.estado);
  TEST_ASSERT_EQUAL(Saida::QUENTE, d.saida);  // 04:10 é transição -> QUENTE
}

void test_histerese_limitada_pela_faixa() {
  // Faixa estreita 19-21, H=5: alvos limitados à própria faixa
  Faixa f{19.0f, 21.0f};
  TEST_ASSERT_EQUAL_FLOAT(21.0f, alvoAquecimento(f, 5.0f));
  TEST_ASSERT_EQUAL_FLOAT(19.0f, alvoResfriamento(f, 5.0f));
  TEST_ASSERT_EQUAL(EstadoTermico::AQUECENDO, atualizarHisterese(EstadoTermico::AQUECENDO, 20.9f, f, 5.0f));
  TEST_ASSERT_EQUAL(EstadoTermico::NORMAL, atualizarHisterese(EstadoTermico::AQUECENDO, 21.0f, f, 5.0f));
  // Salto direto de abaixo para acima da faixa
  TEST_ASSERT_EQUAL(EstadoTermico::ESFRIANDO, atualizarHisterese(EstadoTermico::AQUECENDO, 25.0f, f, 2.0f));
}

void test_24h_normal_fora_do_horario_fica_quente() {
  DecisaoAuto d = decidirAutomatico(entradaBase(27.5f, EstadoTermico::NORMAL, hm(23, 0)));
  TEST_ASSERT_EQUAL(Saida::QUENTE, d.saida);
  TEST_ASSERT_EQUAL(Motivo::FORA_HORARIO_24H, d.motivo);
}

void test_24h_normal_dentro_do_horario_segue_horario() {
  DecisaoAuto d = decidirAutomatico(entradaBase(27.5f, EstadoTermico::NORMAL, hm(12, 0)));
  TEST_ASSERT_EQUAL(Saida::FRIA, d.saida);
  TEST_ASSERT_EQUAL(Motivo::HORARIO, d.motivo);
  d = decidirAutomatico(entradaBase(27.5f, EstadoTermico::NORMAL, hm(21, 45)));
  TEST_ASSERT_EQUAL(Saida::QUENTE, d.saida);
  TEST_ASSERT_EQUAL(Motivo::HORARIO_TRANSICAO, d.motivo);
}

void test_regra_24h_desativada_tem_periodo_escuro() {
  EntradaAuto e = entradaBase(20.0f, EstadoTermico::NORMAL, hm(23, 0));
  e.luz24h = false;
  DecisaoAuto d = decidirAutomatico(e);
  TEST_ASSERT_EQUAL(Saida::DESLIGADA, d.saida);
  TEST_ASSERT_EQUAL(Motivo::ESCURO, d.motivo);
  e.minuto = hm(12, 0);
  d = decidirAutomatico(e);
  TEST_ASSERT_EQUAL(Saida::FRIA, d.saida);  // só horário, ignora temperatura
}

void test_sem_temperatura_usa_horario_e_quente_fora() {
  EntradaAuto e = entradaBase(0.0f, EstadoTermico::AQUECENDO, hm(12, 0));
  e.tempValida = false;
  DecisaoAuto d = decidirAutomatico(e);
  TEST_ASSERT_EQUAL(Saida::FRIA, d.saida);
  TEST_ASSERT_EQUAL(Motivo::SEM_SENSOR, d.motivo);
  e.minuto = hm(2, 0);
  d = decidirAutomatico(e);
  TEST_ASSERT_EQUAL(Saida::QUENTE, d.saida);
}

void test_sem_hora_controla_pela_temperatura() {
  EntradaAuto e = entradaBase(27.5f, EstadoTermico::NORMAL, 0);
  e.horaValida = false;
  e.luz24h = false;  // mesmo com a regra desligada, sem hora não apaga
  DecisaoAuto d = decidirAutomatico(e);
  TEST_ASSERT_EQUAL(Saida::QUENTE, d.saida);
  TEST_ASSERT_EQUAL(Motivo::SEM_HORA, d.motivo);
  e.temp = 31.0f;
  d = decidirAutomatico(e);
  TEST_ASSERT_EQUAL(Saida::FRIA, d.saida);
}

void test_modos() {
  TEST_ASSERT_EQUAL(Saida::DESLIGADA, decidirSaida(Modo::MONITORAMENTO, Saida::QUENTE_FRIA, Saida::QUENTE));
  TEST_ASSERT_EQUAL(Saida::QUENTE_FRIA, decidirSaida(Modo::MANUAL, Saida::QUENTE_FRIA, Saida::QUENTE));
  TEST_ASSERT_EQUAL(Saida::QUENTE, decidirSaida(Modo::AUTOMATICO, Saida::QUENTE_FRIA, Saida::QUENTE));
  TEST_ASSERT_EQUAL(Modo::MANUAL, proximoModo(Modo::AUTOMATICO));
  TEST_ASSERT_EQUAL(Modo::AUTOMATICO, proximoModo(Modo::MONITORAMENTO));
  TEST_ASSERT_EQUAL(Saida::DESLIGADA, proximaSaidaManual(Saida::QUENTE_FRIA));
}

// ----------------------------------------------------------------------------
// Sensores
// ----------------------------------------------------------------------------
void test_sensor_principal_e_reserva() {
  LeituraTemp l = escolherTemperatura(true, 25.5f, true, 26.0f);
  TEST_ASSERT_TRUE(l.valida);
  TEST_ASSERT_EQUAL(FonteTemp::DS18B20, l.fonte);
  TEST_ASSERT_EQUAL_FLOAT(25.5f, l.valor);

  l = escolherTemperatura(true, -127.0f, true, 26.0f);  // DS18B20 desconectado
  TEST_ASSERT_TRUE(l.valida);
  TEST_ASSERT_EQUAL(FonteTemp::DHT22, l.fonte);

  l = escolherTemperatura(false, 0.0f, true, 26.0f);
  TEST_ASSERT_EQUAL(FonteTemp::DHT22, l.fonte);

  l = escolherTemperatura(true, 85.0f, true, NAN);  // absurda + DHT falhou
  TEST_ASSERT_FALSE(l.valida);
  TEST_ASSERT_EQUAL(FonteTemp::NENHUMA, l.fonte);

  l = escolherTemperatura(true, -25.0f, true, 120.0f);
  TEST_ASSERT_FALSE(l.valida);
}

void test_media_movel_e_troca_de_sensor() {
  FiltroTemperatura f;
  LeituraTemp l = f.aplicar({true, 20.0f, FonteTemp::DS18B20});
  TEST_ASSERT_EQUAL_FLOAT(20.0f, l.valor);
  l = f.aplicar({true, 22.0f, FonteTemp::DS18B20});
  TEST_ASSERT_EQUAL_FLOAT(21.0f, l.valor);
  for (int i = 0; i < 10; i++) l = f.aplicar({true, 30.0f, FonteTemp::DS18B20});
  TEST_ASSERT_EQUAL_FLOAT(30.0f, l.valor);  // janela curta (5)
  // Troca para o reserva: o filtro recomeça
  l = f.aplicar({true, 25.0f, FonteTemp::DHT22});
  TEST_ASSERT_EQUAL_FLOAT(25.0f, l.valor);
  l = f.aplicar({false, 0.0f, FonteTemp::NENHUMA});
  TEST_ASSERT_FALSE(l.valida);
}

// ----------------------------------------------------------------------------
// Alarme
// ----------------------------------------------------------------------------
void test_alarme_silenciar_e_rearmar() {
  Faixa f{26.0f, 29.0f};
  EstadoAlarme a;
  atualizarAlarme(a, true, 27.0f, f);
  TEST_ASSERT_FALSE(alarmeAtivo(a));
  TEST_ASSERT_FALSE(silenciarAlarme(a));  // nada para silenciar

  atualizarAlarme(a, true, 30.0f, f);
  TEST_ASSERT_TRUE(alarmeAtivo(a));
  TEST_ASSERT_EQUAL(TipoAlarme::TEMP_ALTA, a.tipo);
  TEST_ASSERT_TRUE(buzzerDeveTocar(a, 0));
  TEST_ASSERT_TRUE(buzzerDeveTocar(a, 199));
  TEST_ASSERT_FALSE(buzzerDeveTocar(a, 200));
  TEST_ASSERT_FALSE(buzzerDeveTocar(a, 1999));
  TEST_ASSERT_TRUE(buzzerDeveTocar(a, 2000));

  TEST_ASSERT_TRUE(silenciarAlarme(a));
  TEST_ASSERT_TRUE(alarmeAtivo(a));         // aviso visual continua
  TEST_ASSERT_FALSE(buzzerDeveTocar(a, 0));  // sem som

  atualizarAlarme(a, false, 0.0f, f);  // muda o tipo: continua silenciado
  TEST_ASSERT_EQUAL(TipoAlarme::SENSOR, a.tipo);
  TEST_ASSERT_TRUE(a.silenciado);

  atualizarAlarme(a, true, 28.0f, f);  // voltou à faixa: rearma
  TEST_ASSERT_FALSE(alarmeAtivo(a));
  TEST_ASSERT_FALSE(a.silenciado);

  atualizarAlarme(a, true, 25.0f, f);  // novo alarme toca de novo
  TEST_ASSERT_EQUAL(TipoAlarme::TEMP_BAIXA, a.tipo);
  TEST_ASSERT_TRUE(buzzerDeveTocar(a, 0));
}

// ----------------------------------------------------------------------------
// Proteção dos relés
// ----------------------------------------------------------------------------
void test_rele_tempo_minimo() {
  EstadoRele r;
  TEST_ASSERT_TRUE(atualizarRele(r, true, 1000, 30000));   // primeira troca imediata
  TEST_ASSERT_FALSE(atualizarRele(r, false, 20000, 30000));
  TEST_ASSERT_TRUE(r.ligado);
  TEST_ASSERT_TRUE(atualizarRele(r, false, 31000, 30000));
  TEST_ASSERT_FALSE(r.ligado);
  TEST_ASSERT_FALSE(atualizarRele(r, false, 99999, 30000));  // sem mudança
  // Volta do millis()
  EstadoRele r2;
  atualizarRele(r2, true, 0xFFFFF000UL, 30000);
  TEST_ASSERT_FALSE(atualizarRele(r2, false, 0x00001000UL, 30000));  // só 8 s
  TEST_ASSERT_TRUE(atualizarRele(r2, false, 0x00008000UL, 30000));
}

// ----------------------------------------------------------------------------
// Simulação, validação e textos
// ----------------------------------------------------------------------------
void test_simulacao() {
  float t = 25.0f;
  float tq = simularTemperatura(t, true, false, 2.0f, 22.0f);
  float tf = simularTemperatura(t, false, true, 2.0f, 22.0f);
  TEST_ASSERT_TRUE(tq > t);  // halógenas aquecem
  TEST_ASSERT_TRUE(tf < t);  // com LEDs a 25 °C, esfria em direção a ~24,5
}

void test_validacao() {
  ConfigControle c = configPadrao();
  TEST_ASSERT_NULL(validarConfig(c));
  c.histerese = 0.1f;
  TEST_ASSERT_NOT_NULL(validarConfig(c));
  c = configPadrao();
  c.horarios[0] = {hm(5, 0), hm(5, 0)};
  TEST_ASSERT_NOT_NULL(validarConfig(c));
  c = configPadrao();
  c.faixaPoedeira = {28.0f, 20.0f};
  TEST_ASSERT_NOT_NULL(validarConfig(c));
  c = configPadrao();
  c.semanaFixa = 7;
  TEST_ASSERT_NOT_NULL(validarConfig(c));
  TEST_ASSERT_NOT_NULL(validarSenhaAp("1234567"));
  TEST_ASSERT_NULL(validarSenhaAp("12345678"));
  TEST_ASSERT_NULL(validarSenhaSta(""));
  TEST_ASSERT_NOT_NULL(validarSenhaSta("123"));
  TEST_ASSERT_NOT_NULL(validarPotencia(-1.0f));
}

void test_textos() {
  uint16_t m;
  TEST_ASSERT_TRUE(horaDeTexto("23:30", m));
  TEST_ASSERT_EQUAL_UINT16(hm(23, 30), m);
  TEST_ASSERT_FALSE(horaDeTexto("24:00", m));
  TEST_ASSERT_FALSE(horaDeTexto("7:30", m));
  char b[6];
  formatarHora(hm(4, 5), b);
  TEST_ASSERT_EQUAL_STRING("04:05", b);
  Saida s;
  TEST_ASSERT_TRUE(saidaDeTexto("QUENTE+FRIA", s));
  TEST_ASSERT_EQUAL(Saida::QUENTE_FRIA, s);
  TEST_ASSERT_EQUAL_STRING("AUTOMATICO", nomeModo(Modo::AUTOMATICO));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_faixas_por_semana);
  RUN_TEST(test_faixa_poedeira_usa_limites_do_usuario);
  RUN_TEST(test_fase_cria_pintinhas_de_postura);
  RUN_TEST(test_semana_avanca_pela_data_de_alojamento);
  RUN_TEST(test_datas);
  RUN_TEST(test_horario_normal);
  RUN_TEST(test_horario_passando_da_meia_noite);
  RUN_TEST(test_transicao_frango_semana1);
  RUN_TEST(test_transicao_zero_e_editavel);
  RUN_TEST(test_24h_abaixo_da_faixa_quente_acima_fria);
  RUN_TEST(test_24h_histerese_aquecendo);
  RUN_TEST(test_24h_histerese_esfriando);
  RUN_TEST(test_histerese_limitada_pela_faixa);
  RUN_TEST(test_24h_normal_fora_do_horario_fica_quente);
  RUN_TEST(test_24h_normal_dentro_do_horario_segue_horario);
  RUN_TEST(test_regra_24h_desativada_tem_periodo_escuro);
  RUN_TEST(test_sem_temperatura_usa_horario_e_quente_fora);
  RUN_TEST(test_sem_hora_controla_pela_temperatura);
  RUN_TEST(test_modos);
  RUN_TEST(test_sensor_principal_e_reserva);
  RUN_TEST(test_media_movel_e_troca_de_sensor);
  RUN_TEST(test_alarme_silenciar_e_rearmar);
  RUN_TEST(test_rele_tempo_minimo);
  RUN_TEST(test_simulacao);
  RUN_TEST(test_validacao);
  RUN_TEST(test_textos);
  return UNITY_END();
}
