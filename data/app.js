/* =============================================================================
 * AviControl - aplicativo (JavaScript puro, sem bibliotecas)
 *
 * O mesmo aplicativo funciona de três jeitos ("transportes"):
 *   - Wi-Fi:      aberto pelo próprio ESP32 (http://192.168.4.1)
 *   - Bluetooth:  publicado na internet / instalado no celular, conecta ao
 *                 equipamento por BLE (Web Bluetooth), como apps de relógio
 *   - Demonstração: interface completa com dados fictícios, sem equipamento
 * O ESP32 decide tudo; o aplicativo só lê o estado e envia pedidos.
 * Horários vindos do controlador são "epoch local": formatados com getUTC*.
 * ===========================================================================*/
(function () {
  'use strict';

  var INTERVALO_ESTADO_MS = 3000;
  var BLE = {
    SERVICO: '7a1c0001-3b2e-4c8f-9d10-5a7e6c0a1b01',
    REQ: '7a1c0002-3b2e-4c8f-9d10-5a7e6c0a1b01',
    RESP: '7a1c0003-3b2e-4c8f-9d10-5a7e6c0a1b01'
  };

  var transporte = null;   // transporte em uso (null = tela Conectar)
  var token = '';
  var estado = null;
  var telaAtual = 'monitor';
  var periodoHist = '24h';
  var dadosHist = null;
  var timerSistema = null;
  var acaoPendente = null;
  var pedidoInstalacao = null;

  // ---------------------------------------------------------------------------
  // Utilitários
  // ---------------------------------------------------------------------------
  function $(id) { return document.getElementById(id); }
  function texto(id, v) { var e = $(id); if (e) e.textContent = v; }
  function mostrar(el, sim) { el.classList.toggle('oculto', !sim); }
  function dois(n) { return (n < 10 ? '0' : '') + n; }
  function esperar(ms) { return new Promise(function (r) { setTimeout(r, ms); }); }

  function chaveToken() { return 'avi_token_' + (transporte ? transporte.nome + '_' + transporte.rotulo : ''); }
  function lerToken() { try { return sessionStorage.getItem(chaveToken()) || ''; } catch (e) { return ''; } }
  function gravarToken(t) { token = t; try { if (t) sessionStorage.setItem(chaveToken(), t); else sessionStorage.removeItem(chaveToken()); } catch (e) {} }

  function epochLocalAgora() { var a = new Date(); return Math.floor(a.getTime() / 1000) - a.getTimezoneOffset() * 60; }
  function fmtDataHora(epoch) {
    if (!epoch) return '--';
    var d = new Date(epoch * 1000);
    return dois(d.getUTCDate()) + '/' + dois(d.getUTCMonth() + 1) + ' ' + dois(d.getUTCHours()) + ':' + dois(d.getUTCMinutes());
  }
  function fmtHora(epoch) { var d = new Date(epoch * 1000); return dois(d.getUTCHours()) + ':' + dois(d.getUTCMinutes()); }
  function fmtDia(epoch) { var d = new Date(epoch * 1000); return dois(d.getUTCDate()) + '/' + dois(d.getUTCMonth() + 1); }
  function fmtDuracao(seg) {
    if (seg === null || seg === undefined) return '--';
    var h = Math.floor(seg / 3600), m = Math.round((seg % 3600) / 60);
    if (m === 60) { h++; m = 0; }
    return h > 0 ? (h + ' h ' + dois(m) + ' min') : (m + ' min');
  }
  function fmtNum(v, casas) { return Number(v).toFixed(casas).replace('.', ','); }
  function fmtUptime(s) {
    var d = Math.floor(s / 86400), h = Math.floor((s % 86400) / 3600), m = Math.floor((s % 3600) / 60);
    return (d ? d + ' d ' : '') + h + ' h ' + dois(m) + ' min';
  }
  // ---------------------------------------------------------------------------
  // Textos em linguagem simples
  // ---------------------------------------------------------------------------
  function nomeSaida(s) { return { 'DESLIGADA': '⚫ Apagadas', 'QUENTE': '🔥 Quente', 'FRIA': '❄ Fria', 'QUENTE+FRIA': '🔥❄ As duas' }[s] || s; }
  function saidaNaFrase(s) { return { 'DESLIGADA': 'todas apagadas', 'QUENTE': 'só a quente', 'FRIA': 'só a fria', 'QUENTE+FRIA': 'as duas acesas' }[s] || s; }
  function nomeModo(m) { return { 'AUTOMATICO': 'Automático', 'MANUAL': 'Manual', 'MONITORAMENTO': 'Só observar' }[m] || m; }
  function nomeAlarme(detalhe) {
    return { 'TEMP_BAIXA': 'Temperatura baixa demais', 'TEMP_ALTA': 'Temperatura alta demais', 'SENSOR': 'Problema no sensor' }[detalhe] || 'Temperatura fora do ideal';
  }
  function grau(v) { return fmtNum(v, 1) + ' °C'; }

  // O que o aparelho está fazendo, em uma frase
  function fraseAcao(e) {
    var alvo = (e.alvo !== null && e.alvo !== undefined) ? grau(e.alvo) : '';
    var f = {
      MONITORAMENTO: 'Está só observando: as luzes ficam apagadas. Continua medindo e avisando.',
      MANUAL: 'Você escolheu as luzes (' + saidaNaFrase(e.saidaManual) + '). O aparelho não troca sozinho.',
      AQUECENDO: 'Está frio. A luz quente está acesa para aquecer até ' + alvo + '.',
      ESFRIANDO: 'Está quente. A luz quente foi apagada e só a fria fica acesa, até baixar para ' + alvo + '.',
      HORARIO_TRANSICAO: 'Temperatura boa. É começo ou fim do dia: a luz quente fica acesa, como manda o horário.',
      HORARIO: 'Temperatura boa. A luz fria está acesa, como manda o horário.',
      ESCURO: 'Fora do horário de luz: as luzes ficam apagadas para as aves descansarem.',
      FORA_HORARIO_24H: 'Temperatura boa. Fora do horário de luz, a luz quente fica acesa para manter o calor.',
      SEM_SENSOR: 'Não está conseguindo medir a temperatura. Por segurança, segue o horário das luzes.',
      SEM_HORA: 'O relógio está sem hora, então controla só pela temperatura. Acerte a hora em Ajustes.'
    }[e.motivoCodigo];
    if (!f) f = e.motivo;  // aparelho com firmware antigo
    if (e.aguardandoRele) f += ' A troca das luzes acontece em até 30 segundos.';
    return f;
  }

  var timerAviso = null;
  function aviso(msg, erro) {
    var a = $('aviso');
    a.textContent = msg;
    a.classList.toggle('erro-aviso', !!erro);
    mostrar(a, true);
    clearTimeout(timerAviso);
    timerAviso = setTimeout(function () { mostrar(a, false); }, erro ? 5000 : 2500);
  }

  function baixarArquivo(nome, conteudo, tipo) {
    var url = URL.createObjectURL(new Blob([conteudo], { type: tipo }));
    var a = document.createElement('a');
    a.href = url; a.download = nome;
    document.body.appendChild(a); a.click(); a.remove();
    setTimeout(function () { URL.revokeObjectURL(url); }, 2000);
  }

  // ===========================================================================
  // TRANSPORTE 1: Wi-Fi (aplicativo servido pelo próprio ESP32)
  // ===========================================================================
  function TransporteHttp() { this.nome = 'wifi'; this.rotulo = 'Wi-Fi'; }
  TransporteHttp.prototype.pedir = function (metodo, caminho, corpo, tk) {
    var op = { method: metodo, headers: {}, cache: 'no-store' };
    if (tk) op.headers['X-Token'] = tk;
    if (corpo !== undefined) { op.headers['Content-Type'] = 'application/json'; op.body = JSON.stringify(corpo); }
    var ctrl = ('AbortController' in window) ? new AbortController() : null;
    if (ctrl) { op.signal = ctrl.signal; setTimeout(function () { ctrl.abort(); }, 8000); }
    return fetch(caminho, op).then(function (r) {
      return r.text().then(function (t) { return { status: r.status, texto: t }; });
    });
  };
  TransporteHttp.prototype.desconectar = function () {};

  // ===========================================================================
  // TRANSPORTE 2: Bluetooth (Web Bluetooth -> serviço GATT do AviControl)
  // Quadros: [flags][seq][dados]  (flags bit0 = último quadro)
  // ===========================================================================
  function TransporteBle(dispositivo) {
    this.nome = 'bluetooth';
    this.disp = dispositivo;
    this.rotulo = dispositivo.name || 'AviControl';
    this.fila = Promise.resolve();
    this.proximoId = 1;
    this.atual = null;
    this.intencional = false;
    this.aoCair = null;
    var self = this;
    dispositivo.addEventListener('gattserverdisconnected', function () {
      if (self.atual) self.atual.falha(new Error('Bluetooth desconectado.'));
      if (!self.intencional && self.aoCair) self.aoCair();
    });
  }

  TransporteBle.prototype.conectar = async function () {
    var srv = await this.disp.gatt.connect();
    var svc = await srv.getPrimaryService(BLE.SERVICO);
    this.chReq = await svc.getCharacteristic(BLE.REQ);
    this.chResp = await svc.getCharacteristic(BLE.RESP);
    this.chResp.addEventListener('characteristicvaluechanged', this._quadro.bind(this));
    await this.chResp.startNotifications();
  };

  // Depois de uma falha, o resto da resposta antiga ainda pode estar chegando:
  // os quadros são descartados até o último (ou até 2,5 s), antes do próximo pedido.
  TransporteBle.prototype._esperarDreno = function () {
    var self = this;
    if (!this.drenando) return Promise.resolve();
    return new Promise(function (ok) {
      var t = setTimeout(function () { self.drenando = false; self._fimDreno = null; ok(); }, 2500);
      self._fimDreno = function () { clearTimeout(t); self._fimDreno = null; ok(); };
    });
  };

  TransporteBle.prototype._quadro = function (ev) {
    var dv = ev.target.value;
    var v = new Uint8Array(dv.buffer, dv.byteOffset, dv.byteLength);
    if (v.length < 2) return;
    var a = this.atual;
    if (!a || this.drenando) {
      if (this.drenando && (v[0] & 1)) { this.drenando = false; if (this._fimDreno) this._fimDreno(); }
      return;
    }
    if (v[1] !== (a.seq & 255)) {
      this.drenando = !(v[0] & 1);
      a.falha(Object.assign(new Error('quadro perdido'), { repetir: true }));
      return;
    }
    a.seq++;
    a.partes.push(v.slice(2));
    if (v[0] & 1) {
      var total = 0, i;
      for (i = 0; i < a.partes.length; i++) total += a.partes[i].length;
      var tudo = new Uint8Array(total), pos = 0;
      for (i = 0; i < a.partes.length; i++) { tudo.set(a.partes[i], pos); pos += a.partes[i].length; }
      var txt = new TextDecoder('utf-8').decode(tudo);
      var quebra = txt.indexOf('\n');
      var cab = {};
      try { cab = JSON.parse(txt.substring(0, quebra)); } catch (e) { a.falha(Object.assign(new Error('resposta inválida'), { repetir: true })); return; }
      if (cab.id !== a.id) { a.falha(Object.assign(new Error('resposta trocada'), { repetir: true })); return; }
      a.ok({ status: cab.s, texto: txt.substring(quebra + 1) });
    }
  };

  TransporteBle.prototype._uma = function (metodo, caminho, corpo, tk) {
    var self = this;
    return this._esperarDreno().then(function () { return new Promise(function (resolve, reject) {
      var timer = setTimeout(function () { self.drenando = true; a.falha(new Error('O equipamento não respondeu.')); },
                             caminho.indexOf('.csv') >= 0 ? 90000 : 15000);
      var id = self.proximoId++;
      var a = {
        id: id, seq: 0, partes: [],
        ok: function (r) { clearTimeout(timer); self.atual = null; resolve(r); },
        falha: function (e) { clearTimeout(timer); self.atual = null; reject(e); }
      };
      self.atual = a;
      var msg = { id: id, m: metodo, p: caminho };
      if (corpo !== undefined) msg.b = corpo;
      if (tk) msg.t = tk;
      var bytes = new TextEncoder().encode(JSON.stringify(msg));
      var TAM = 180;
      var n = Math.max(1, Math.ceil(bytes.length / TAM));
      (async function () {
        for (var i = 0; i < n; i++) {
          var pedaco = bytes.slice(i * TAM, (i + 1) * TAM);
          var q = new Uint8Array(pedaco.length + 2);
          q[0] = (i === n - 1) ? 1 : 0;
          q[1] = i & 255;
          q.set(pedaco, 2);
          if (self.chReq.writeValueWithResponse) await self.chReq.writeValueWithResponse(q);
          else await self.chReq.writeValue(q);
        }
      })().catch(function (e) { a.falha(e); });
    }); });
  };

  TransporteBle.prototype.pedir = function (metodo, caminho, corpo, tk) {
    var self = this;
    var p = this.fila.then(function () {
      if (!self.disp.gatt.connected) throw new Error('Bluetooth desconectado.');
      return self._uma(metodo, caminho, corpo, tk).catch(function (e) {
        if (e.repetir) return esperar(300).then(function () { return self._uma(metodo, caminho, corpo, tk); });
        throw e;
      });
    });
    this.fila = p.catch(function () {});
    return p;
  };

  TransporteBle.prototype.desconectar = function () {
    this.intencional = true;
    try { if (this.disp.gatt.connected) this.disp.gatt.disconnect(); } catch (e) {}
  };

  // ===========================================================================
  // TRANSPORTE 3: Demonstração (simula um equipamento dentro do aplicativo)
  // ===========================================================================
  var TABELA = [[32, 35], [29, 32], [26, 29], [23, 26], [20, 23], [19, 21]];
  function minutos(hhmm) { var p = hhmm.split(':'); return Number(p[0]) * 60 + Number(p[1]); }
  function hojeIso(deslocDias) {
    var d = new Date(Date.now() + (deslocDias || 0) * 86400000);
    return d.getFullYear() + '-' + dois(d.getMonth() + 1) + '-' + dois(d.getDate());
  }

  function TransporteDemo() {
    this.nome = 'demo';
    this.rotulo = 'Demonstração';
    this.t = 24.6;
    this.modo = 'AUTOMATICO';
    this.saidaManual = 'DESLIGADA';
    this.saida = 'QUENTE';
    this.termico = 'NORMAL';
    this.reserva = false;
    this.silenciado = false;
    this.ultimo = Date.now();
    this.inicio = Date.now();
    this.alarmeInicio = null;
    this.cfg = {
      fase: 'FRANGO', dataAlojamento: hojeIso(-15), semanaFixa: 0,
      horarios: { frangoSemana1: { liga: '00:30', desliga: '23:30' }, frangoSemana2a6: { liga: '04:00', desliga: '22:00' },
                  poedeira: { liga: '04:00', desliga: '20:00' },
                  criaSemana1: { liga: '01:00', desliga: '23:00' }, criaSemana2a6: { liga: '05:00', desliga: '19:00' } },
      transicaoMin: 30, luz24h: true, histerese: 2.0, poedeira: { min: 20.0, max: 28.0 },
      potencia: { quente: 20.0, fria: 3.0 }, lampadasPorCircuito: 2,
      wifi: { apSsid: 'Galinheiro-TCC', staSsid: '', staSenhaDefinida: false }
    };
  }

  TransporteDemo.prototype._semana = function () {
    if (this.cfg.semanaFixa) return this.cfg.semanaFixa;
    var dias = Math.floor((Date.parse(hojeIso()) - Date.parse(this.cfg.dataAlojamento)) / 86400000);
    return Math.min(6, Math.max(1, Math.floor(dias / 7) + 1));
  };
  TransporteDemo.prototype._faixa = function () {
    if (this.cfg.fase === 'POEDEIRA') return { min: this.cfg.poedeira.min, max: this.cfg.poedeira.max };
    var f = TABELA[this._semana() - 1]; return { min: f[0], max: f[1] };
  };
  TransporteDemo.prototype._horario = function () {
    if (this.cfg.fase === 'POEDEIRA') return this.cfg.horarios.poedeira;
    if (this.cfg.fase === 'CRIA') return this._semana() <= 1 ? this.cfg.horarios.criaSemana1 : this.cfg.horarios.criaSemana2a6;
    return this._semana() <= 1 ? this.cfg.horarios.frangoSemana1 : this.cfg.horarios.frangoSemana2a6;
  };
  TransporteDemo.prototype._saidaHorario = function (min) {
    var h = this._horario(), li = minutos(h.liga), de = minutos(h.desliga);
    var dentro = li < de ? (min >= li && min < de) : (min >= li || min < de);
    if (!dentro) return 'DESLIGADA';
    var dur = (de - li + 1440) % 1440, dec = (min - li + 1440) % 1440;
    return (dec < this.cfg.transicaoMin || dur - dec <= this.cfg.transicaoMin) ? 'QUENTE' : 'FRIA';
  };

  // Mesma regra do firmware (simplificada para a demonstração)
  TransporteDemo.prototype._passo = function () {
    var agora = Date.now();
    var dt = Math.min(120, (agora - this.ultimo) / 1000) * 6; // 6x mais rápido
    this.ultimo = agora;
    var q = this.saida === 'QUENTE' || this.saida === 'QUENTE+FRIA';
    var f = this.saida === 'FRIA' || this.saida === 'QUENTE+FRIA';
    for (var k = 0; k < Math.ceil(dt / 2); k++) this.t += (0.01 * (22 - this.t) + (q ? 0.2 : 0) + (f ? 0.025 : 0)) * Math.min(2, dt);
    var fx = this._faixa(), H = this.cfg.histerese, t = this.t;
    if (this.termico === 'AQUECENDO' && t >= Math.min(fx.max, fx.min + H)) this.termico = 'NORMAL';
    if (this.termico === 'ESFRIANDO' && t <= Math.max(fx.min, fx.max - H)) this.termico = 'NORMAL';
    if (this.termico === 'NORMAL') this.termico = t < fx.min ? 'AQUECENDO' : (t > fx.max ? 'ESFRIANDO' : 'NORMAL');
    var sh = this._saidaHorario(Math.floor((epochLocalAgora() % 86400) / 60));
    var auto, motivo, codigo, alvo = null;
    function horario(s) { return s === 'DESLIGADA' ? 'ESCURO' : (s === 'QUENTE' ? 'HORARIO_TRANSICAO' : 'HORARIO'); }
    if (!this.cfg.luz24h) { auto = sh; codigo = horario(sh); }
    else if (this.termico === 'AQUECENDO') { auto = 'QUENTE'; codigo = 'AQUECENDO'; alvo = Math.min(fx.max, fx.min + H); }
    else if (this.termico === 'ESFRIANDO') { auto = 'FRIA'; codigo = 'ESFRIANDO'; alvo = Math.max(fx.min, fx.max - H); }
    else if (sh === 'DESLIGADA') { auto = 'QUENTE'; codigo = 'FORA_HORARIO_24H'; }
    else { auto = sh; codigo = horario(sh); }
    if (this.modo === 'MONITORAMENTO') { this.saida = 'DESLIGADA'; codigo = 'MONITORAMENTO'; alvo = null; }
    else if (this.modo === 'MANUAL') { this.saida = this.saidaManual; codigo = 'MANUAL'; alvo = null; }
    else this.saida = auto;
    motivo = codigo.toLowerCase().replace(/_/g, ' ') + (alvo !== null ? ' até ' + fmtNum(alvo, 1) + ' °C' : '');
    var foraFaixa = t < fx.min || t > fx.max;
    if (foraFaixa && this.alarmeInicio === null) this.alarmeInicio = epochLocalAgora();
    if (!foraFaixa) { this.alarmeInicio = null; this.silenciado = false; }
    return { fx: fx, motivo: motivo, codigo: codigo, alvo: alvo };
  };

  TransporteDemo.prototype._estado = function () {
    var p = this._passo(), t = Math.round(this.t * 10) / 10, el = epochLocalAgora(), d = new Date(el * 1000);
    var h = this._horario();
    return {
      versao: '1.0.0 (demo)', simulacao: false, horaValida: true, epoch: el,
      hora: dois(d.getUTCHours()) + ':' + dois(d.getUTCMinutes()) + ':' + dois(d.getUTCSeconds()),
      data: dois(d.getUTCDate()) + '/' + dois(d.getUTCMonth() + 1) + '/' + d.getUTCFullYear(),
      temperatura: t, fonte: 'DS18B20', sensorReserva: false, umidade: Math.round(70 - (t - 22) * 1.2),
      faixa: p.fx, situacao: t < p.fx.min ? 'abaixo' : (t > p.fx.max ? 'acima' : 'dentro'),
      modo: this.modo, saida: this.saida, saidaDesejada: this.saida, saidaManual: this.saidaManual,
      motivo: p.motivo, motivoCodigo: p.codigo, alvo: p.alvo, aguardandoRele: false,
      estadoTermico: this.termico, fase: this.cfg.fase, semana: this._semana(),
      semanaFixa: this.cfg.semanaFixa, luz24h: this.cfg.luz24h, horario: { liga: h.liga, desliga: h.desliga },
      alarme: { ativo: this.alarmeInicio !== null, tipo: this.alarmeInicio !== null ? 'TEMPERATURA' : 'NENHUM',
                detalhe: this.alarmeInicio === null ? 'NENHUM' : (t < p.fx.min ? 'TEMP_BAIXA' : 'TEMP_ALTA'), silenciado: this.silenciado },
      reserva: this.reserva, reservaDesejada: this.reserva, uptime: Math.floor((Date.now() - this.inicio) / 1000) + 93600,
      dispositivo: 'AviControl-DEMO'
    };
  };

  TransporteDemo.prototype._historico = function (periodo) {
    var passo = periodo === '7d' ? 900 : 300, janela = periodo === '7d' ? 7 * 86400 : 86400;
    var agora = epochLocalAgora(), t0 = agora - janela, pts = [];
    t0 -= t0 % passo;
    for (var t = t0; t <= agora; t += passo) {
      var h = (t % 86400) / 3600;
      var temp = 27.5 + 2.2 * Math.sin((h - 9) / 24 * 2 * Math.PI) + 0.4 * Math.sin(t / 5000);
      var saida = temp < 26.5 ? 1 : 2;
      pts.push([t, Math.round(temp * 10), Math.round(62 + 5 * Math.cos(h)), saida | ((temp < 26 || temp > 29) ? 16 : 0)]);
    }
    return { periodo: periodo, passo: passo, agora: agora, horaValida: true,
             potQuenteW: this.cfg.potencia.quente * 2, potFriaW: this.cfg.potencia.fria * 2, pontos: pts };
  };

  TransporteDemo.prototype._csv = function () {
    var h = this._historico('7d'), linhas = ['data_hora;temperatura_C;umidade_pct;saida;modo;alarme;sensor_reserva;rele_reserva'];
    var nomes = ['DESLIGADA', 'QUENTE', 'FRIA', 'QUENTE+FRIA'];
    h.pontos.forEach(function (p) {
      var d = new Date(p[0] * 1000);
      linhas.push(dois(d.getUTCDate()) + '/' + dois(d.getUTCMonth() + 1) + '/' + d.getUTCFullYear() + ' ' +
                  dois(d.getUTCHours()) + ':' + dois(d.getUTCMinutes()) + ';' + fmtNum(p[1] / 10, 1) + ';' + p[2] + ';' +
                  nomes[p[3] & 3] + ';AUTOMATICO;' + ((p[3] & 16) ? 'sim' : 'nao') + ';nao;nao');
    });
    return linhas.join('\r\n') + '\r\n';
  };

  TransporteDemo.prototype.pedir = function (metodo, caminho, corpo, tk) {
    var self = this, agora = epochLocalAgora();
    function r(status, obj) { return esperar(120).then(function () { return { status: status, texto: typeof obj === 'string' ? obj : JSON.stringify(obj) }; }); }
    var rota = caminho.split('?')[0];
    var periodo = (caminho.match(/periodo=(\w+)/) || [])[1] || '24h';
    if (metodo === 'GET') {
      if (rota === '/api/estado') return r(200, this._estado());
      if (rota === '/api/config') { var c = JSON.parse(JSON.stringify(this.cfg)); c.semanaAtual = this._semana(); return r(200, c); }
      if (rota === '/api/historico') return r(200, this._historico(periodo));
      if (rota === '/api/historico.csv') return r(200, this._csv());
      if (rota === '/api/alarmes') {
        var lista = [];
        if (this.alarmeInicio !== null) lista.push({ tipo: 'TEMPERATURA', detalhe: this.t < this._faixa().min ? 'TEMP_BAIXA' : 'TEMP_ALTA', inicio: this.alarmeInicio, fim: null, emCurso: true, interrompido: false, duracaoS: agora - this.alarmeInicio });
        lista.push({ tipo: 'SENSOR', detalhe: 'SENSOR', inicio: agora - 3 * 3600, fim: agora - 9000, emCurso: false, interrompido: false, duracaoS: 1800 });
        lista.push({ tipo: 'TEMPERATURA', detalhe: 'TEMP_ALTA', inicio: agora - 30 * 3600, fim: agora - 29 * 3600, emCurso: false, interrompido: false, duracaoS: 3600 });
        return r(200, { agora: agora, alarmes: lista });
      }
      if (rota === '/api/sistema') return r(200, {
        versao: '1.0.0 (demo)', compilado: '--', simulacao: false, uptime: Math.floor((Date.now() - this.inicio) / 1000) + 93600,
        motivoReset: 'energia ligada', chip: 'ESP32 (demonstração)', memoriaLivre: 152000, memoriaMinima: 131000,
        fsUsado: 98304, fsTotal: 917504, registrosHistorico: 312, transporte: 'demo',
        wifi: { apSsid: 'Galinheiro-TCC', apIp: '192.168.4.1', clientes: 0, staSsid: this.cfg.wifi.staSsid, staConectado: false, staIp: null, rssi: null, mdns: 'avicontrol.local' },
        ble: { nome: 'AviControl-DEMO', conectado: true },
        reles: { quente: { acionamentos: 42, horas: 31.25 }, fria: { acionamentos: 40, horas: 58.5 }, reserva: { acionamentos: 0, horas: 0 } },
        sensores: { ds18b20: Math.round(this.t * 10) / 10, dht22: Math.round((this.t + 0.4) * 10) / 10, diferenca: 0.4, alertaDiferenca: false, emUso: 'DS18B20' },
        rtc: { presente: true, horaValida: true, temperatura: 24.8 }
      });
      return r(404, { ok: false, erro: 'Endpoint não encontrado.' });
    }
    // POST
    if (rota === '/api/login') {
      if (corpo && corpo.senha === 'avicontrol') return r(200, { ok: true, token: 'demo0000000000000000000000000000' });
      return r(403, { ok: false, erro: 'Senha incorreta. Na demonstração, use: avicontrol' });
    }
    if (rota === '/api/logout') return r(200, { ok: true });
    if (tk !== 'demo0000000000000000000000000000') return r(401, { ok: false, erro: 'Faça login para alterar o equipamento.' });
    if (rota === '/api/controle') {
      if (corpo.apagarTudo) { self.modo = 'MONITORAMENTO'; self.reserva = false; }
      if (corpo.modo) self.modo = corpo.modo;
      if (corpo.saida) self.saidaManual = corpo.saida;
      if (corpo.silenciar && self.alarmeInicio !== null) self.silenciado = true;
      if (typeof corpo.reserva === 'boolean') self.reserva = corpo.reserva;
      return r(200, { ok: true, mensagem: 'Comando enviado ao controlador.' });
    }
    if (rota === '/api/config') {
      if (corpo.histerese !== undefined && (corpo.histerese < 0.5 || corpo.histerese > 10)) return r(400, { ok: false, erro: 'Histerese deve ficar entre 0,5 e 10 °C.' });
      if (corpo.poedeira && corpo.poedeira.max - corpo.poedeira.min < 1) return r(400, { ok: false, erro: 'O limite alto deve ser pelo menos 1 °C maior que o baixo.' });
      var rede = !!corpo.wifi && (corpo.wifi.apSenha !== undefined || corpo.wifi.staSsid !== self.cfg.wifi.staSsid);
      ['fase', 'dataAlojamento', 'semanaFixa', 'horarios', 'transicaoMin', 'luz24h', 'histerese', 'poedeira', 'potencia'].forEach(function (k) {
        if (corpo[k] !== undefined) self.cfg[k] = corpo[k];
      });
      if (corpo.wifi && corpo.wifi.staSsid !== undefined) self.cfg.wifi.staSsid = corpo.wifi.staSsid;
      return r(200, { ok: true, reiniciarNecessario: rede, mensagem: 'Configuração salva (demonstração).' });
    }
    if (rota === '/api/rtc') return r(200, { ok: true, mensagem: 'Relógio acertado (demonstração).' });
    if (rota === '/api/reiniciar') return r(200, { ok: true, mensagem: 'Na demonstração não há o que reiniciar.' });
    return r(404, { ok: false, erro: 'Endpoint não encontrado.' });
  };
  TransporteDemo.prototype.desconectar = function () {};

  // ===========================================================================
  // API (independente do transporte)
  // ===========================================================================
  function api(metodo, caminho, corpo) {
    if (!transporte) return Promise.reject(new Error('Nenhum equipamento conectado.'));
    return transporte.pedir(metodo, caminho, corpo, token).then(function (r) {
      var j = {};
      try { j = JSON.parse(r.texto); } catch (e) { j = {}; }
      if (r.status < 200 || r.status >= 300) {
        var e2 = new Error(j.erro || ('Erro ' + r.status));
        e2.status = r.status;
        throw e2;
      }
      return j;
    });
  }

  function acao(metodo, caminho, corpo, msgOk) {
    return api(metodo, caminho, corpo).then(function (j) {
      aviso(j.mensagem || msgOk || 'Feito.');
      setTimeout(atualizarEstado, 400);
      return j;
    }).catch(function (e) {
      if (e.status === 401) {
        gravarToken('');
        acaoPendente = function () { return acao(metodo, caminho, corpo, msgOk); };
        abrirLogin();
      } else {
        aviso(e.message || 'Falha de comunicação.', true);
      }
      throw e;
    });
  }

  // ===========================================================================
  // Conectar / desconectar
  // ===========================================================================
  function statusConectar(msg, erro) {
    var s = $('cn-status');
    s.textContent = msg || '';
    s.classList.toggle('erro', !!erro);
    mostrar(s, !!msg);
  }

  function mostrarConectar(msg, erro) {
    pararTransporte();
    statusConectar(msg, erro);
    mostrar($('conectar'), true);
    var bt = navigator.bluetooth;
    $('cn-ble').disabled = !bt;
    if (!bt) {
      texto('cn-ble-dica', !window.isSecureContext
        ? 'O Bluetooth só funciona com o aplicativo aberto pelo endereço publicado (https) ou instalado.'
        : 'Este navegador não tem Bluetooth. No Android use o Chrome; no iPhone, o navegador "Bluefy".');
    }
    // Equipamentos já autorizados antes (quando o navegador permite lembrar)
    mostrar($('cn-reconectar'), false);
    if (bt && bt.getDevices) {
      bt.getDevices().then(function (lista) {
        var d = lista.filter(function (x) { return (x.name || '').indexOf('AviControl') === 0; })[0];
        if (!d) return;
        var b = $('cn-reconectar');
        b.textContent = 'Reconectar a ' + d.name;
        b.onclick = function () { conectarBle(d); };
        mostrar(b, true);
      }).catch(function () {});
    }
    var ios = /iPhone|iPad|iPod/.test(navigator.userAgent) && !window.navigator.standalone;
    mostrar($('cn-ios'), ios);
    mostrar($('cn-instalar'), !!pedidoInstalacao);
  }

  function pararTransporte() {
    if (transporte) transporte.desconectar();
    transporte = null;
    estado = null;
    mostrar($('faixa-demo'), false);
    mostrar($('faixa-offline'), false);
    mostrar($('faixa-alarme'), false);
  }

  function comecar(t) {
    transporte = t;
    token = lerToken();
    falhasSeguidas = 0;
    mostrar($('conectar'), false);
    mostrar($('faixa-demo'), t.nome === 'demo');
    texto('topo-transporte', t.nome === 'wifi' ? 'Wi-Fi' : (t.nome === 'bluetooth' ? 'Bluetooth' : 'Demo'));
    abrirTela('monitor');
    atualizarEstado();
  }

  async function conectarBle(dispositivo) {
    statusConectar('Conectando...');
    try {
      if (!dispositivo) {
        dispositivo = await navigator.bluetooth.requestDevice({
          filters: [{ services: [BLE.SERVICO] }, { namePrefix: 'AviControl' }],
          optionalServices: [BLE.SERVICO]
        });
      }
      statusConectar('Conectando a ' + (dispositivo.name || 'AviControl') + '...');
      var t = new TransporteBle(dispositivo);
      await t.conectar();
      t.aoCair = function () { reconectarBle(t); };
      comecar(t);
      aviso('Conectado a ' + t.rotulo + ' por Bluetooth.');
    } catch (e) {
      if (e && e.name === 'NotFoundError') { statusConectar(''); return; } // usuário cancelou
      statusConectar('Não foi possível conectar: ' + (e && e.message ? e.message : e), true);
    }
  }

  async function reconectarBle(t) {
    if (transporte !== t) return;
    texto('faixa-offline', 'Bluetooth desconectado. Reconectando...');
    mostrar($('faixa-offline'), true);
    $('topo-ponto').className = 'ponto falha';
    for (var i = 0; i < 10 && transporte === t; i++) {
      await esperar(3000);
      try {
        await t.conectar();
        mostrar($('faixa-offline'), false);
        aviso('Bluetooth reconectado.');
        atualizarEstado();
        return;
      } catch (e) { /* tenta de novo */ }
    }
    if (transporte === t) mostrarConectar('A conexão Bluetooth caiu. Aproxime-se do equipamento e conecte de novo.', true);
  }

  $('cn-ble').addEventListener('click', function () { conectarBle(null); });
  $('cn-demo').addEventListener('click', function () { comecar(new TransporteDemo()); });
  $('faixa-demo-sair').addEventListener('click', function () { mostrarConectar(); });
  $('cn-instalar').addEventListener('click', function () {
    if (!pedidoInstalacao) return;
    pedidoInstalacao.prompt();
    pedidoInstalacao.userChoice.finally(function () { pedidoInstalacao = null; mostrar($('cn-instalar'), false); });
  });
  window.addEventListener('beforeinstallprompt', function (e) {
    e.preventDefault();
    pedidoInstalacao = e;
    mostrar($('cn-instalar'), true);
  });

  function desconectarPerguntando() {
    if (!transporte) return;
    if (transporte.nome === 'wifi') { aviso('Conectado pelo Wi-Fi do equipamento (' + location.host + ').'); return; }
    if (!confirm('Desconectar de ' + transporte.rotulo + '?')) return;
    mostrarConectar();
  }
  $('topo-conexao').addEventListener('click', desconectarPerguntando);
  $('s-desconectar').addEventListener('click', desconectarPerguntando);

  // ===========================================================================
  // Login
  // ===========================================================================
  function abrirLogin() {
    texto('login-titulo', 'Digite a senha');
    $('login-senha').value = '';
    mostrar($('login-erro'), false);
    mostrar($('login'), true);
    setTimeout(function () { $('login-senha').focus(); }, 50);
  }

  $('form-login').addEventListener('submit', function (ev) {
    ev.preventDefault();
    api('POST', '/api/login', { senha: $('login-senha').value }).then(function (j) {
      gravarToken(j.token);
      mostrar($('login'), false);
      var p = acaoPendente; acaoPendente = null;
      if (p) p().catch(function () {});
    }).catch(function (e) {
      $('login-erro').textContent = e.message;
      mostrar($('login-erro'), true);
    });
  });
  $('login-cancelar').addEventListener('click', function () { acaoPendente = null; mostrar($('login'), false); });

  $('c-sair').addEventListener('click', function () {
    api('POST', '/api/logout', {}).catch(function () {});
    gravarToken('');
    aviso('Login encerrado.');
  });

  // ===========================================================================
  // Abas
  // ===========================================================================
  function abrirTela(nome) {
    telaAtual = nome;
    var abas = document.querySelectorAll('.aba');
    for (var i = 0; i < abas.length; i++) abas[i].classList.toggle('ativa', abas[i].getAttribute('data-tela') === nome);
    var telas = document.querySelectorAll('.tela');
    for (var j = 0; j < telas.length; j++) telas[j].classList.toggle('ativa', telas[j].id === 'tela-' + nome);
    clearInterval(timerSistema);
    if (nome === 'config') carregarConfig();
    if (nome === 'historico') carregarHistorico();
    if (nome === 'sistema') { carregarSistema(); timerSistema = setInterval(carregarSistema, 10000); }
    window.scrollTo(0, 0);
  }
  var botoesAba = document.querySelectorAll('.aba');
  for (var ia = 0; ia < botoesAba.length; ia++) {
    botoesAba[ia].addEventListener('click', function () { abrirTela(this.getAttribute('data-tela')); });
  }

  // ===========================================================================
  // Estado (polling)
  // ===========================================================================
  var falhasSeguidas = 0;
  var pedindoEstado = false;
  function atualizarEstado() {
    if (!transporte || pedindoEstado) return Promise.resolve();
    var t = transporte;
    pedindoEstado = true;
    return api('GET', '/api/estado').then(function (e) {
      if (transporte !== t) return;
      estado = e;
      falhasSeguidas = 0;
      $('topo-ponto').className = 'ponto ok';
      mostrar($('faixa-offline'), false);
      desenharEstado(e);
    }).catch(function () {
      if (transporte !== t) return;
      falhasSeguidas++;
      if (falhasSeguidas >= 2) {
        $('topo-ponto').className = 'ponto falha';
        texto('faixa-offline', 'Sem comunicação com o controlador. Tentando de novo...');
        mostrar($('faixa-offline'), true);
      }
    }).then(function () { pedindoEstado = false; });
  }

  // Cartão grande do topo: situação geral em uma frase
  function desenharSituacao(e) {
    var temp = e.temperatura === null ? null : grau(e.temperatura);
    var ic, tit, txt, cls;
    if (e.alarme.ativo && e.alarme.tipo === 'SENSOR') {
      cls = 'sensor'; ic = '⚠️'; tit = 'Problema no sensor de temperatura';
      txt = 'O aparelho não está conseguindo medir a temperatura. Confira os fios dos sensores.';
    } else if (e.alarme.ativo && e.alarme.detalhe === 'TEMP_BAIXA') {
      cls = 'frio'; ic = '🥶'; tit = 'Temperatura BAIXA DEMAIS';
      txt = 'Está ' + temp + '. O mínimo ideal é ' + grau(e.faixa.min) + '.';
    } else if (e.alarme.ativo && e.alarme.detalhe === 'TEMP_ALTA') {
      cls = 'quente'; ic = '🥵'; tit = 'Temperatura ALTA DEMAIS';
      txt = 'Está ' + temp + '. O máximo ideal é ' + grau(e.faixa.max) + '.';
    } else if (e.alarme.ativo) {
      cls = 'quente'; ic = '⚠️'; tit = 'Temperatura fora do ideal';
      txt = 'O ideal é de ' + grau(e.faixa.min) + ' a ' + grau(e.faixa.max) + '.';
    } else {
      cls = 'ok'; ic = '✅'; tit = 'Tudo certo';
      txt = 'A temperatura está boa para as aves (' + fmtNum(e.faixa.min, 1) + ' a ' + grau(e.faixa.max) + ').';
    }
    $('st-card').className = 'cartao situacao ' + cls;
    texto('st-icone', ic);
    texto('st-titulo', tit);
    texto('st-texto', txt);
    var notas = [];
    if (e.alarme.ativo && e.alarme.silenciado) notas.push('🔇 O som do alarme foi desligado. O aviso continua até a temperatura voltar ao normal.');
    if (e.sensorReserva) notas.push('ℹ️ Usando o sensor reserva. Confira a sonda principal.');
    if (!e.horaValida) notas.push('🕒 O relógio do aparelho está sem hora. Acerte em Ajustes.');
    texto('st-nota', notas.join(' '));
    mostrar($('st-nota'), notas.length > 0);
  }

  // Régua de cores: frio | ideal | quente, com um marcador na temperatura atual
  function desenharRegua(e) {
    var lo = e.faixa.min - 6, hi = e.faixa.max + 6, total = hi - lo;
    $('g-frio').style.width = ((e.faixa.min - lo) / total * 100) + '%';
    $('g-ideal').style.width = ((e.faixa.max - e.faixa.min) / total * 100) + '%';
    $('g-quente').style.width = ((hi - e.faixa.max) / total * 100) + '%';
    texto('g-min', '◀ mais frio');
    texto('g-max', 'mais quente ▶');
    var m = $('g-marcador');
    if (e.temperatura === null) { mostrar(m, false); return; }
    var pos = Math.max(0, Math.min(1, (e.temperatura - lo) / total));
    m.style.left = (pos * 100) + '%';
    mostrar(m, true);
  }

  function desenharEstado(e) {
    var agora = new Date();
    texto('topo-hora', e.horaValida ? e.hora.substring(0, 5) : '--:--');
    mostrar($('faixa-simulacao'), !!e.simulacao);

    // Início
    desenharSituacao(e);
    desenharRegua(e);
    texto('m-temp', e.temperatura === null ? '--' : fmtNum(e.temperatura, 1));
    texto('m-faixa', fmtNum(e.faixa.min, 1) + ' a ' + grau(e.faixa.max));
    texto('m-umid', e.umidade === null ? '--' : e.umidade);
    texto('m-saida', nomeSaida(e.saida));
    $('m-saida').style.color = e.saida === 'QUENTE' ? 'var(--quente)' : (e.saida === 'FRIA' ? 'var(--fria)' : '');
    texto('m-acao', fraseAcao(e));

    // Mais detalhes
    texto('m-situacao', { 'abaixo': 'abaixo do ideal', 'dentro': 'dentro do ideal', 'acima': 'acima do ideal', 'sem leitura': 'sem medição' }[e.situacao] || '--');
    texto('m-modo', nomeModo(e.modo));
    var nomeCriacao = { FRANGO: 'Frango', CRIA: 'Pintinhas de postura (cria)', POEDEIRA: 'Galinha poedeira' }[e.fase] || e.fase;
    texto('m-fase', e.fase === 'POEDEIRA' ? nomeCriacao : (nomeCriacao + ', semana ' + e.semana + (e.semanaFixa ? ' (escolhida à mão)' : '')));
    texto('m-horario', 'acende ' + e.horario.liga + ', apaga ' + e.horario.desliga);
    texto('m-24h', e.luz24h ? 'sim' : 'não');
    var txtAlarme = e.alarme.ativo ? nomeAlarme(e.alarme.detalhe) + (e.alarme.silenciado ? ' (som desligado)' : '') : 'nenhum';
    texto('m-alarme', txtAlarme);
    $('m-alarme').style.color = e.alarme.ativo ? 'var(--alerta)' : 'var(--ok)';
    texto('m-fonte', e.fonte === 'NENHUMA' ? 'nenhum funcionando' : (e.sensorReserva ? 'reserva (DHT22)' : 'principal (sonda DS18B20)'));
    texto('m-reserva', e.reserva ? 'ligada' : 'desligada');
    texto('m-hora', e.horaValida ? (e.data + ' ' + e.hora) : 'sem hora (acerte em Ajustes)');
    texto('m-atualizado', dois(agora.getHours()) + ':' + dois(agora.getMinutes()) + ':' + dois(agora.getSeconds()));
    texto('m-motivo', e.motivo);

    // Faixa de alarme no topo de todas as telas
    var faixa = $('faixa-alarme');
    mostrar(faixa, e.alarme.ativo);
    var txtFaixa = '⚠️ PROBLEMA NO SENSOR';
    if (e.alarme.detalhe === 'TEMP_BAIXA') txtFaixa = '🥶 TEMPERATURA BAIXA DEMAIS' + (e.temperatura !== null ? ': ' + grau(e.temperatura) : '');
    else if (e.alarme.detalhe === 'TEMP_ALTA') txtFaixa = '🥵 TEMPERATURA ALTA DEMAIS' + (e.temperatura !== null ? ': ' + grau(e.temperatura) : '');
    texto('faixa-alarme-texto', txtFaixa + (e.alarme.silenciado ? ' (som desligado)' : ''));
    faixa.classList.toggle('frio', e.alarme.detalhe === 'TEMP_BAIXA');
    mostrar($('faixa-silenciar'), e.alarme.ativo && !e.alarme.silenciado);

    // Luzes
    marcar('#c-modos [data-modo]', 'data-modo', e.modo);
    marcar('#c-saidas [data-saida]', 'data-saida', e.modo === 'MANUAL' ? e.saidaManual : '');
    $('c-silenciar').disabled = !(e.alarme.ativo && !e.alarme.silenciado);
    texto('c-alarme-info', !e.alarme.ativo ? 'Nenhum alarme agora.'
      : (e.alarme.silenciado ? 'Som desligado (' + nomeAlarme(e.alarme.detalhe).toLowerCase() + '). O aviso continua na tela até a temperatura voltar ao normal; depois o alarme volta a funcionar sozinho.'
                             : 'Alarme tocando: ' + nomeAlarme(e.alarme.detalhe).toLowerCase() + '.'));
    texto('c-reserva-estado', e.reserva ? 'LIGADA' : 'desligada');
    $('c-reserva').textContent = e.reservaDesejada ? 'Desligar tomada extra' : 'Ligar tomada extra';

    texto('cf-hora-ctrl', e.horaValida ? (e.data + ' ' + e.hora) : 'sem hora');
  }

  function marcar(seletor, attr, valor) {
    var bs = document.querySelectorAll(seletor);
    for (var i = 0; i < bs.length; i++) bs[i].classList.toggle('selecionado', bs[i].getAttribute(attr) === valor);
  }

  // ===========================================================================
  // Controle
  // ===========================================================================
  function ligarCliques(seletor, fn) {
    var bs = document.querySelectorAll(seletor);
    for (var i = 0; i < bs.length; i++) bs[i].addEventListener('click', fn);
  }
  ligarCliques('#c-modos [data-modo]', function () {
    var m = this.getAttribute('data-modo');
    if (m === 'MONITORAMENTO' && !confirm('Passar para "Só observar"? As luzes vão apagar.')) return;
    acao('POST', '/api/controle', { modo: m }, 'Agora: ' + nomeModo(m)).catch(function () {});
  });
  ligarCliques('#c-saidas [data-saida]', function () {
    var s = this.getAttribute('data-saida');
    acao('POST', '/api/controle', { modo: 'MANUAL', saida: s }, 'Luzes: ' + saidaNaFrase(s)).catch(function () {});
  });
  function silenciar() { acao('POST', '/api/controle', { silenciar: true }, 'Som do alarme desligado.').catch(function () {}); }
  $('c-silenciar').addEventListener('click', silenciar);
  $('faixa-silenciar').addEventListener('click', silenciar);
  $('c-apagar').addEventListener('click', function () {
    if (!confirm('Apagar todas as luzes e a tomada extra? O aparelho vai só observar.')) return;
    acao('POST', '/api/controle', { apagarTudo: true }, 'Tudo apagado. O aparelho está só observando.').catch(function () {});
  });
  $('c-reserva').addEventListener('click', function () {
    var ligar = !(estado && estado.reservaDesejada);
    if (!confirm(ligar ? 'Ligar a tomada extra? Confira se o que está ligado nela é seguro.' : 'Desligar a tomada extra?')) return;
    acao('POST', '/api/controle', { reserva: ligar }, ligar ? 'Tomada extra ligada.' : 'Tomada extra desligada.').catch(function () {});
  });

  // ===========================================================================
  // Configuração
  // ===========================================================================
  var DICA_FASE = {
    FRANGO: 'Frango para abate. A temperatura ideal baixa a cada semana, da 1ª à 6ª.',
    CRIA: 'Futuras poedeiras nas primeiras 6 semanas de vida. A temperatura ideal baixa a cada semana, como no frango, mas com menos horas de luz.',
    POEDEIRA: 'Galinhas já botando ovos. Você escolhe a temperatura mínima e máxima.'
  };
  function ajustarCamposFase() {
    var fase = $('cf-fase').value;
    function vis(sel, sim) { var els = document.querySelectorAll(sel); for (var i = 0; i < els.length; i++) mostrar(els[i], sim); }
    vis('.so-poedeira', fase === 'POEDEIRA');
    vis('.so-semanal', fase !== 'POEDEIRA');
    vis('.hor-FRANGO', fase === 'FRANGO');
    vis('.hor-CRIA', fase === 'CRIA');
    vis('.hor-POEDEIRA', fase === 'POEDEIRA');
    texto('cf-fase-dica', DICA_FASE[fase] || '');
  }
  $('cf-fase').addEventListener('change', ajustarCamposFase);

  function carregarConfig() {
    mostrar($('cf-erro'), false);
    api('GET', '/api/config').then(function (c) {
      $('cf-fase').value = c.fase;
      $('cf-data').value = c.dataAlojamento || '';
      $('cf-semana').value = String(c.semanaFixa);
      texto('cf-semana-atual', 'Semana em uso agora: ' + c.semanaAtual);
      $('cf-pmin').value = c.poedeira.min;
      $('cf-pmax').value = c.poedeira.max;
      $('cf-h1-liga').value = c.horarios.frangoSemana1.liga;
      $('cf-h1-desliga').value = c.horarios.frangoSemana1.desliga;
      $('cf-h2-liga').value = c.horarios.frangoSemana2a6.liga;
      $('cf-h2-desliga').value = c.horarios.frangoSemana2a6.desliga;
      $('cf-h3-liga').value = c.horarios.poedeira.liga;
      $('cf-h3-desliga').value = c.horarios.poedeira.desliga;
      // Aparelho com firmware antigo não tem a fase de cria
      var temCria = !!c.horarios.criaSemana1;
      $('cf-fase').querySelector('option[value="CRIA"]').disabled = !temCria;
      if (temCria) {
        $('cf-h4-liga').value = c.horarios.criaSemana1.liga;
        $('cf-h4-desliga').value = c.horarios.criaSemana1.desliga;
        $('cf-h5-liga').value = c.horarios.criaSemana2a6.liga;
        $('cf-h5-desliga').value = c.horarios.criaSemana2a6.desliga;
      }
      $('cf-transicao').value = c.transicaoMin;
      $('cf-24h').checked = !!c.luz24h;
      $('cf-histerese').value = c.histerese;
      $('cf-pot-q').value = c.potencia.quente;
      $('cf-pot-f').value = c.potencia.fria;
      $('cf-sta-ssid').value = c.wifi.staSsid || '';
      $('cf-senha-app').value = '';
      $('cf-senha-ap').value = '';
      $('cf-sta-senha').value = '';
      ajustarCamposFase();
    }).catch(function (e) { aviso('Não foi possível ler a configuração: ' + e.message, true); });
  }

  function num(id) { var v = $(id).value.replace(',', '.'); return v === '' ? NaN : Number(v); }

  $('form-config').addEventListener('submit', function (ev) {
    ev.preventDefault();
    var erro = $('cf-erro');
    mostrar(erro, false);
    var corpo = {
      fase: $('cf-fase').value,
      semanaFixa: Number($('cf-semana').value),
      horarios: {
        frangoSemana1: { liga: $('cf-h1-liga').value, desliga: $('cf-h1-desliga').value },
        frangoSemana2a6: { liga: $('cf-h2-liga').value, desliga: $('cf-h2-desliga').value },
        poedeira: { liga: $('cf-h3-liga').value, desliga: $('cf-h3-desliga').value }
      },
      transicaoMin: Math.round(num('cf-transicao')),
      luz24h: $('cf-24h').checked,
      histerese: num('cf-histerese'),
      poedeira: { min: num('cf-pmin'), max: num('cf-pmax') },
      potencia: { quente: num('cf-pot-q'), fria: num('cf-pot-f') }
    };
    if ($('cf-data').value) corpo.dataAlojamento = $('cf-data').value;
    if ($('cf-h4-liga').value) {
      corpo.horarios.criaSemana1 = { liga: $('cf-h4-liga').value, desliga: $('cf-h4-desliga').value };
      corpo.horarios.criaSemana2a6 = { liga: $('cf-h5-liga').value, desliga: $('cf-h5-desliga').value };
    }
    var msgs = [];  // verificação rápida (o ESP32 valida de novo)
    if (isNaN(corpo.transicaoMin)) msgs.push('Informe a transição em minutos.');
    if (isNaN(corpo.histerese)) msgs.push('Informe a histerese.');
    if (isNaN(corpo.poedeira.min) || isNaN(corpo.poedeira.max)) msgs.push('Informe os limites da poedeira.');
    if (isNaN(corpo.potencia.quente) || isNaN(corpo.potencia.fria)) msgs.push('Informe as potências das lâmpadas.');
    if (msgs.length) { erro.textContent = msgs.join(' '); mostrar(erro, true); return; }
    acao('POST', '/api/config', corpo, 'Configuração salva.').then(function () {
      setTimeout(carregarConfig, 600);
    }).catch(function (e) {
      if (e.status !== 401) { erro.textContent = e.message; mostrar(erro, true); }
    });
  });

  $('form-rede').addEventListener('submit', function (ev) {
    ev.preventDefault();
    var erro = $('rd-erro');
    mostrar(erro, false);
    var corpo = { wifi: { staSsid: $('cf-sta-ssid').value.trim() } };
    if ($('cf-senha-app').value) corpo.senhaApp = $('cf-senha-app').value;
    if ($('cf-senha-ap').value) corpo.wifi.apSenha = $('cf-senha-ap').value;
    if ($('cf-sta-senha').value) corpo.wifi.staSenha = $('cf-sta-senha').value;
    if (!corpo.wifi.staSsid) corpo.wifi.staSenha = '';
    acao('POST', '/api/config', corpo).then(function (j) {
      if (j.reiniciarNecessario && confirm('Reiniciar agora para aplicar o Wi-Fi?')) {
        acao('POST', '/api/reiniciar', {}).catch(function () {});
      }
    }).catch(function (e) {
      if (e.status !== 401) { erro.textContent = e.message; mostrar(erro, true); }
    });
  });

  $('cf-rtc').addEventListener('click', function () {
    var agora = new Date();
    acao('POST', '/api/rtc', { epoch: Math.floor(agora.getTime() / 1000), fuso: -agora.getTimezoneOffset() }, 'Relógio acertado.').catch(function () {});
  });
  setInterval(function () {
    if (telaAtual !== 'config') return;
    var a = new Date();
    texto('cf-hora-cel', dois(a.getDate()) + '/' + dois(a.getMonth() + 1) + '/' + a.getFullYear() + ' ' + dois(a.getHours()) + ':' + dois(a.getMinutes()) + ':' + dois(a.getSeconds()));
  }, 1000);

  // ===========================================================================
  // Histórico
  // ===========================================================================
  ligarCliques('#h-periodo [data-periodo]', function () {
    periodoHist = this.getAttribute('data-periodo');
    marcar('#h-periodo [data-periodo]', 'data-periodo', periodoHist);
    carregarHistorico();
  });

  function carregarHistorico() {
    texto('h-info', 'Carregando...');
    api('GET', '/api/historico?periodo=' + periodoHist).then(function (h) {
      dadosHist = h;
      desenharGrafico();
      calcularConsumo(h);
    }).catch(function (e) { texto('h-info', 'Falha ao carregar o histórico: ' + e.message); });
    api('GET', '/api/alarmes').then(desenharAlarmes).catch(function () {
      texto('h-alarmes', 'Falha ao carregar os alarmes.');
    });
  }

  $('h-csv').addEventListener('click', function () {
    if (!transporte) return;
    if (transporte.nome === 'wifi') { window.location.href = '/api/historico.csv'; return; }
    aviso(transporte.nome === 'bluetooth' ? 'Baixando pelo Bluetooth (pode levar alguns segundos)...' : 'Gerando CSV...');
    transporte.pedir('GET', '/api/historico.csv', undefined, token).then(function (r) {
      if (r.status !== 200) throw new Error('Erro ' + r.status);
      baixarArquivo('avicontrol_historico.csv', r.texto, 'text/csv;charset=utf-8');
    }).catch(function (e) { aviso('Falha ao exportar: ' + e.message, true); });
  });

  function corCss(nome) { return getComputedStyle(document.documentElement).getPropertyValue(nome).trim() || '#000'; }

  function desenharGrafico() {
    var h = dadosHist;
    var cv = $('h-grafico');
    var dpr = window.devicePixelRatio || 1;
    var largura = cv.clientWidth, altura = 320;
    cv.width = Math.round(largura * dpr);
    cv.height = Math.round(altura * dpr);
    cv.style.height = altura + 'px';
    var g = cv.getContext('2d');
    g.setTransform(dpr, 0, 0, dpr, 0, 0);
    g.clearRect(0, 0, largura, altura);

    var cTexto = corCss('--texto'), cSuave = corCss('--texto-suave'), cBorda = corCss('--borda');
    var cUmid = corCss('--umid'), cQuente = corCss('--quente'), cFria = corCss('--fria'), cAlarme = corCss('--alerta'), cOk = corCss('--ok');
    g.font = '12px system-ui, sans-serif';

    var pts = (h && h.pontos) || [];
    if (!h || !h.horaValida || pts.length === 0) {
      g.fillStyle = cSuave;
      g.fillText(h && !h.horaValida ? 'Relógio sem hora: acerte em Config.' : 'Ainda não há registros (1 a cada 5 min).', 10, 30);
      texto('h-info', pts.length + ' registros.');
      return;
    }

    var esq = 38, dir = 38, topo = 10, faixasAlt = 42, baseX = 18;
    var plotAlt = altura - topo - faixasAlt - baseX - 6;
    var x0 = esq, x1 = largura - dir;
    var tFim = h.agora, tIni = h.agora - (h.periodo === '7d' ? 7 * 86400 : 86400);
    function X(t) { return x0 + (t - tIni) / (tFim - tIni) * (x1 - x0); }

    var tMin = Infinity, tMax = -Infinity, i;
    for (i = 0; i < pts.length; i++) if (pts[i][1] !== null) { tMin = Math.min(tMin, pts[i][1] / 10); tMax = Math.max(tMax, pts[i][1] / 10); }
    if (estado) { tMin = Math.min(tMin, estado.faixa.min); tMax = Math.max(tMax, estado.faixa.max); }
    if (!isFinite(tMin)) { tMin = 15; tMax = 35; }
    tMin = Math.floor(tMin - 1); tMax = Math.ceil(tMax + 1);
    function YT(t) { return topo + (tMax - t) / (tMax - tMin) * plotAlt; }
    function YU(u) { return topo + (100 - u) / 100 * plotAlt; }

    if (estado) {
      g.fillStyle = cOk; g.globalAlpha = 0.12;
      g.fillRect(x0, YT(estado.faixa.max), x1 - x0, YT(estado.faixa.min) - YT(estado.faixa.max));
      g.globalAlpha = 1;
    }

    g.strokeStyle = cBorda; g.lineWidth = 1; g.fillStyle = cSuave;
    var passoT = (tMax - tMin) > 12 ? 4 : 2;
    g.textAlign = 'right';
    for (var tv = Math.ceil(tMin / passoT) * passoT; tv <= tMax; tv += passoT) {
      var y = YT(tv);
      g.beginPath(); g.moveTo(x0, y); g.lineTo(x1, y); g.stroke();
      g.fillText(tv + '°', x0 - 4, y + 4);
    }
    g.textAlign = 'left';
    g.fillStyle = cUmid;
    for (var uv = 0; uv <= 100; uv += 25) g.fillText(uv + '%', x1 + 4, YU(uv) + 4);

    g.fillStyle = cSuave; g.textAlign = 'center';
    var passoX = h.periodo === '7d' ? 86400 : 4 * 3600;
    var primeiro = Math.ceil(tIni / passoX) * passoX;
    var yBase = altura - 4;
    for (var tx = primeiro; tx <= tFim; tx += passoX) {
      var xx = X(tx);
      g.strokeStyle = cBorda;
      g.beginPath(); g.moveTo(xx, topo); g.lineTo(xx, topo + plotAlt); g.stroke();
      g.fillText(h.periodo === '7d' ? fmtDia(tx) : fmtHora(tx), xx, yBase);
    }

    var maxGap = h.passo * 2.5;
    function linha(idx, Y, cor, larg) {
      g.strokeStyle = cor; g.lineWidth = larg; g.beginPath();
      var ant = null;
      for (var k = 0; k < pts.length; k++) {
        var p = pts[k];
        if (p[idx] === null || p[0] < tIni) { ant = null; continue; }
        var v = idx === 1 ? p[1] / 10 : p[2];
        var px = X(p[0]), py = Y(v);
        if (ant === null || p[0] - ant > maxGap) g.moveTo(px, py); else g.lineTo(px, py);
        ant = p[0];
      }
      g.stroke();
    }
    linha(2, YU, cUmid, 2);
    linha(1, YT, cTexto, 2.5);

    var yF = topo + plotAlt + 6, hF = 11;
    var rotulos = [['Q', cQuente], ['F', cFria], ['A', cAlarme]];
    for (var r = 0; r < 3; r++) {
      g.fillStyle = rotulos[r][1];
      g.textAlign = 'right';
      g.fillText(rotulos[r][0], x0 - 4, yF + r * (hF + 2) + 10);
    }
    for (i = 0; i < pts.length; i++) {
      var p = pts[i];
      if (p[0] < tIni) continue;
      var xa = X(p[0]), xb = X(Math.min(p[0] + h.passo, tFim));
      var w = Math.max(1, xb - xa);
      var saida = p[3] & 3;
      if (saida === 1 || saida === 3) { g.fillStyle = cQuente; g.fillRect(xa, yF, w, hF); }
      if (saida === 2 || saida === 3) { g.fillStyle = cFria; g.fillRect(xa, yF + hF + 2, w, hF); }
      if (p[3] & 16) { g.fillStyle = cAlarme; g.fillRect(xa, yF + 2 * (hF + 2), w, hF); }
    }
    texto('h-info', pts.length + ' medições' + (h.periodo === '7d' ? ' (1 a cada 15 min)' : ' (1 a cada 5 min)') + '. A faixa verde é a temperatura ideal.');
  }

  function calcularConsumo(h) {
    var sq = 0, sf = 0, pts = h.pontos || [];
    for (var i = 0; i < pts.length; i++) {
      var s = pts[i][3] & 3;
      if (s === 1 || s === 3) sq += h.passo;
      if (s === 2 || s === 3) sf += h.passo;
    }
    var kq = sq / 3600 * h.potQuenteW / 1000, kf = sf / 3600 * h.potFriaW / 1000;
    texto('h-tq', fmtDuracao(sq));
    texto('h-tf', fmtDuracao(sf));
    texto('h-kq', fmtNum(kq, 3));
    texto('h-kf', fmtNum(kf, 3));
    texto('h-kt', fmtNum(kq + kf, 3));
  }

  function desenharAlarmes(a) {
    var caixa = $('h-alarmes');
    caixa.innerHTML = '';
    if (!a.alarmes || a.alarmes.length === 0) { caixa.textContent = 'Nenhum alarme registrado.'; return; }
    for (var i = 0; i < a.alarmes.length; i++) {
      var al = a.alarmes[i];
      var item = document.createElement('div');
      item.className = 'item';
      var tipo = (al.detalhe === 'TEMP_BAIXA' ? '🥶 ' : (al.detalhe === 'TEMP_ALTA' ? '🥵 ' : '⚠️ ')) + nomeAlarme(al.detalhe);
      var fim = al.emCurso ? 'ainda acontecendo' : (al.interrompido ? 'interrompido (faltou energia)' : fmtDataHora(al.fim));
      var t = document.createElement('div');
      t.className = 'tipo ' + al.tipo;
      t.textContent = tipo;
      var d = document.createElement('div');
      d.textContent = 'Início: ' + fmtDataHora(al.inicio) + ' · Fim: ' + fim + ' · Duração: ' + fmtDuracao(al.duracaoS);
      item.appendChild(t);
      item.appendChild(d);
      caixa.appendChild(item);
    }
  }

  window.addEventListener('resize', function () { if (telaAtual === 'historico' && dadosHist) desenharGrafico(); });

  // ===========================================================================
  // Sistema
  // ===========================================================================
  function linhasInfo(id, pares) {
    var caixa = $(id);
    caixa.innerHTML = '';
    for (var i = 0; i < pares.length; i++) {
      var d = document.createElement('div');
      var s = document.createElement('span'); s.textContent = pares[i][0];
      var b = document.createElement('b'); b.textContent = pares[i][1];
      if (pares[i][2]) b.style.color = pares[i][2];
      d.appendChild(s); d.appendChild(b);
      caixa.appendChild(d);
    }
  }

  function carregarSistema() {
    if (transporte) {
      linhasInfo('s-conexao', [
        ['Conectado por', { wifi: 'Wi-Fi (' + location.host + ')', bluetooth: 'Bluetooth', demo: 'Demonstração' }[transporte.nome]],
        ['Aparelho', transporte.nome === 'bluetooth' ? transporte.rotulo : ((estado && estado.dispositivo) || '--')],
        ['Senha digitada', token ? 'sim' : 'não']
      ]);
    }
    api('GET', '/api/sistema').then(function (s) {
      var OK = 'var(--ok)', RUIM = 'var(--alerta)', sen0 = s.sensores;
      linhasInfo('s-resumo', [
        ['Funcionando há', fmtUptime(s.uptime)],
        ['Sonda de temperatura', sen0.ds18b20 === null ? '✗ com problema' : '✓ funcionando', sen0.ds18b20 === null ? RUIM : OK],
        ['Sensor de umidade', sen0.dht22 === null ? '✗ com problema' : '✓ funcionando', sen0.dht22 === null ? RUIM : OK],
        ['Os dois sensores concordam', sen0.diferenca === null ? '--' : (sen0.alertaDiferenca ? '✗ diferença de ' + grau(sen0.diferenca) : '✓ sim'), sen0.alertaDiferenca ? RUIM : (sen0.diferenca === null ? '' : OK)],
        ['Relógio', s.rtc.presente && s.rtc.horaValida ? '✓ com a hora certa' : (s.rtc.presente ? '✗ acerte a hora em Ajustes' : '✗ relógio não encontrado'), s.rtc.presente && s.rtc.horaValida ? OK : RUIM],
        ['Celulares no Wi-Fi do aparelho', s.wifi.clientes],
        ['Versão do programa', s.versao]
      ]);
      linhasInfo('s-geral', [
        ['Firmware', s.versao + (s.simulacao ? ' (simulação)' : '')],
        ['Compilado em', s.compilado],
        ['Ligado há', fmtUptime(s.uptime)],
        ['Último reinício', s.motivoReset],
        ['Memória livre', Math.round(s.memoriaLivre / 1024) + ' KB (mín. ' + Math.round(s.memoriaMinima / 1024) + ' KB)'],
        ['Armazenamento', Math.round(s.fsUsado / 1024) + ' / ' + Math.round(s.fsTotal / 1024) + ' KB'],
        ['Registros no histórico', s.registrosHistorico],
        ['RTC DS3231', s.rtc.presente ? ('presente' + (s.rtc.horaValida ? '' : ' (sem hora!)')) : 'NÃO ENCONTRADO', s.rtc.presente && s.rtc.horaValida ? '' : 'var(--alerta)']
      ]);
      var sen = s.sensores;
      linhasInfo('s-sensores', [
        ['DS18B20', sen.ds18b20 === null ? 'falha' : fmtNum(sen.ds18b20, 1) + ' °C', sen.ds18b20 === null ? 'var(--alerta)' : ''],
        ['DHT22', sen.dht22 === null ? 'falha' : fmtNum(sen.dht22, 1) + ' °C', sen.dht22 === null ? 'var(--alerta)' : ''],
        ['Diferença', sen.diferenca === null ? '--' : fmtNum(sen.diferenca, 1) + ' °C' + (sen.alertaDiferenca ? ' (ALERTA > 2 °C)' : ''), sen.alertaDiferenca ? 'var(--alerta)' : ''],
        ['Sensor em uso', sen.emUso],
        ['Temperatura do RTC', s.rtc.temperatura === null ? '--' : fmtNum(s.rtc.temperatura, 1) + ' °C']
      ]);
      var tb = $('s-reles');
      tb.innerHTML = '';
      [['🔥 Quente (IN1)', s.reles.quente], ['❄ Fria (IN2)', s.reles.fria], ['Tomada extra (IN3)', s.reles.reserva]].forEach(function (r) {
        var tr = document.createElement('tr');
        [r[0], r[1].acionamentos, fmtNum(r[1].horas, 1)].forEach(function (v) {
          var td = document.createElement('td'); td.textContent = v; tr.appendChild(td);
        });
        tb.appendChild(tr);
      });
      var w = s.wifi;
      var linhasRede = [
        ['Ponto de acesso', w.apSsid + ' (' + w.apIp + ')'],
        ['Celulares no Wi-Fi', w.clientes],
        ['Rede da propriedade', w.staSsid ? (w.staSsid + (w.staConectado ? ' – conectado' : ' – desconectado')) : 'não configurada'],
        ['IP na propriedade', w.staIp || '--'],
        ['Sinal (RSSI)', w.rssi === null ? '--' : w.rssi + ' dBm'],
        ['Endereço', 'http://' + w.mdns]
      ];
      if (s.ble) linhasRede.push(['Bluetooth', s.ble.nome + (s.ble.conectado ? ' – em uso' : ' – livre')]);
      linhasInfo('s-rede', linhasRede);
    }).catch(function (e) { aviso('Falha ao ler o sistema: ' + e.message, true); });
  }

  $('s-reiniciar').addEventListener('click', function () {
    if (!confirm('Reiniciar o equipamento? O controle volta sozinho em alguns segundos.')) return;
    acao('POST', '/api/reiniciar', {}).catch(function () {});
  });

  // ===========================================================================
  // Início: aberto pelo ESP32? Usa o Wi-Fi. Senão, mostra a tela Conectar.
  // ===========================================================================
  function registrarServiceWorker() {
    if (!('serviceWorker' in navigator) || !window.isSecureContext) return;
    navigator.serviceWorker.register('sw.js').catch(function () {});
  }

  function detectarEsp32() {
    if (location.protocol === 'file:') return Promise.resolve(false);
    var ctrl = ('AbortController' in window) ? new AbortController() : null;
    if (ctrl) setTimeout(function () { ctrl.abort(); }, 2500);
    return fetch('/api/estado', { cache: 'no-store', signal: ctrl ? ctrl.signal : undefined })
      .then(function (r) { return r.ok ? r.json() : null; })
      .then(function (j) { return !!(j && j.versao); })
      .catch(function () { return false; });
  }

  registrarServiceWorker();
  detectarEsp32().then(function (ehEsp32) {
    if (ehEsp32) comecar(new TransporteHttp());
    else mostrarConectar();
  });
  setInterval(atualizarEstado, INTERVALO_ESTADO_MS);
})();
