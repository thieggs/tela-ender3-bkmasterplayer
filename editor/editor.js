// Editor web dos arquivos de personalização da tela (.bktela.json). O desenho é o de
// render.js, igual ao da tela pixel a pixel (testes/teste_editor.mjs).
import { Tela, carregaFontes, desenhaSkin, imagensDe, FONTES, LARGURA, ALTURA } from './render.js';

const LIMITE = 6000; // bytes do arquivo: o que cabe na memória da tela (ESP8266)
const NAO_SIM = ['não', 'sim'];
const ACOES = ['Pausar', 'Próxima', 'Anterior', 'Mudo', 'Relógio', 'Nada', 'Menu rápido'];
// Os ajustes da tela (tela_knob.ino, GRUPOS): chave, nome, valores. Mudou lá, mude aqui.
const AJUSTES = [
  ['Cliques', [['c1', '1 clique', ACOES], ['c2', '2 cliques', ACOES], ['c3', '3 cliques', ACOES]]],
  ['Knob', [['inv', 'Inverter giro', NAO_SIM], ['vol', 'Volume por tec', ['1%', '2%', '5%']]]],
  ['Tela', [['disco', 'Disquinho', NAO_SIM], ['letra', 'Letra', ['automática', 'grande', 'pequena']], ['anim', 'Sem letra', ['aviso', 'barras', 'golfinho']],
    ['tempo', 'Tempo', ['decorrido', 'restante']], ['rolar', 'Rolagem', ['devagar', 'normal', 'rápida']],
    ['bat', 'Baterias', NAO_SIM], ['cores', 'Cores', ['normais', 'invertidas']], ['girar', 'Girar 180°', NAO_SIM]]],
  ['Relógio', [['tema', 'Tema', ['Digital', 'Moderno', 'Analógico', 'Segundos']], ['rel', 'Aparece após', ['10 s', '30 s', '1 min', '5 min', 'nunca']]]],
];

// Os elementos: nome, campos e como chega quando adicionado.
const TIPOS = {
  texto: ['Texto', ['t', 'f', 'x', 'y', 'w', 'al'], { t: '{HH}:{MM}', f: '6x10', x: 4, y: 20 }],
  letra: ['Letra da música', ['x', 'y', 'w', 'h'], { x: 0, y: 21, w: 128, h: 36 }],
  barra: ['Barra', ['x', 'y', 'w', 'h', 'de', 'borda'], { x: 4, y: 58, w: 120, h: 4 }],
  disco: ['Disquinho', ['x', 'y', 'r'], { x: 6, y: 58, r: 3 }],
  baterias: ['Baterias', ['x', 'y'], { x: 128, y: 63 }],
  ponteiros: ['Ponteiros', ['x', 'y', 'r'], { x: 32, y: 32, r: 30 }],
  marcas: ['Marcas do relógio', ['x', 'y', 'r'], { x: 32, y: 32, r: 30 }],
  linha: ['Linha', ['x', 'y', 'x2', 'y2'], { x: 0, y: 12, x2: 127, y2: 12 }],
  caixa: ['Caixa', ['x', 'y', 'w', 'h', 'cheia'], { x: 0, y: 0, w: 128, h: 13 }],
  circulo: ['Círculo', ['x', 'y', 'r', 'cheio'], { x: 64, y: 32, r: 10 }],
  imagem: ['Imagem', ['x', 'y', 'i'], { x: 0, y: 0, i: 0 }],
};
const sim = [[0, 'não'], [1, 'sim']];
// Campo: rótulo, opções (sem = número; 'texto' = texto livre), valor quando falta.
const CAMPOS = {
  t: ['Texto (com {marcadores})', 'texto', ''],
  f: ['Fonte', FONTES.map((f) => [f, f]), '6x10'],
  x: ['x', null, 0], y: ['y', null, 0], x2: ['x final', null, 0], y2: ['y final', null, 0],
  w: ['Largura', null, 0], h: ['Altura', null, 0], r: ['Raio', null, 3],
  al: ['Alinhar', [['e', 'esquerda'], ['c', 'centro'], ['d', 'direita']], 'e'],
  de: ['Mostra', [['musica', 'a música'], ['seg', 'os segundos'], ['vol', 'o volume']], 'musica'],
  borda: ['Borda', sim, 1], cheia: ['Cheia', sim, 0], cheio: ['Cheio', sim, 0],
  i: ['Imagem', null, 0],
  cor: ['Cor', [[1, 'acende'], [0, 'apaga'], [2, 'inverte']], 1],
  se: ['Aparece', [['', 'sempre'], ['tocando', 'tocando'], ['pausado', 'pausado'], ['par', 'segundo par'], ['impar', 'segundo ímpar']], ''],
};
const padrao = (o, k) => (k === 'y' && o.e === 'texto' ? 10 : k === 'x' && o.e === 'baterias' ? 128 : CAMPOS[k][2]);
const EXEMPLOS = ['faixa', 'mostrador', 'estrelas', 'player-grande', 'noite'];

const $ = (s) => document.querySelector(s);
const el = (tag, props = {}, ...filhos) => {
  const e = Object.assign(document.createElement(tag), props);
  e.append(...filhos);
  return e;
};

let skin, aba = 'relogio', sel = -1, imagens = [], amostras = [], amostra, animacao = 0;
let tela, rascunho;

// ---- Estado (a música e a hora de exemplo) ----
function estado() {
  const d = amostra.data, aj = skin.aj || {};
  const semBat = aj.bat === 0;
  return {
    hora: { ano: d.getFullYear(), mes: d.getMonth() + 1, dia: d.getDate(), hora: d.getHours(), min: d.getMinutes(), seg: d.getSeconds(), semana: d.getDay() },
    ms: amostra.ms, tocando: amostra.tocando, titulo: amostra.titulo, artista: amostra.artista, frase: amostra.frase,
    pos: amostra.pos, dur: amostra.dur, vol: amostra.vol, batTela: semBat ? -1 : amostra.batTela, batCel: semBat ? -1 : amostra.batCel,
    lyr: amostra.lyr, mostraVolume: amostra.mostraVolume, letra: aj.letra ?? 0, semLetra: aj.anim ?? 0, msPorPx: [60, 40, 25][aj.rolar ?? 1],
  };
}
function usaAmostra(a) {
  const [ano, mes, dia, h, m, s] = a.hora;
  amostra = { ...a, data: new Date(ano, mes - 1, dia, h, m, s) };
  preencheAmostra();
}

// ---- Desenho ----
const elementos = () => skin[aba];
function pixelsDe(o, e) { // só o elemento, aceso: para achar e marcar
  rascunho.clear();
  desenhaSkin(rascunho, [{ ...o, cor: 1, se: '' }], e, imagens);
  return rascunho.px;
}
function desenha() {
  const e = estado(), lista = elementos();
  tela.clear();
  if (Array.isArray(lista)) desenhaSkin(tela, lista, e, imagens);
  else {
    tela.setFont('6x10');
    const s = aba === 'relogio' ? 'relógio padrão' : 'música: padrão';
    tela.drawUTF8((LARGURA - tela.getUTF8Width(s)) >> 1, 28, s);
    tela.setFont('5x7');
    const d = 'adicione um elemento';
    tela.drawUTF8((LARGURA - tela.getUTF8Width(d)) >> 1, 42, d);
  }
  const marca = Array.isArray(lista) && lista[sel] ? Uint8Array.from(pixelsDe(lista[sel], e)) : null;
  const ctx = $('#tela').getContext('2d'), img = ctx.createImageData(LARGURA, ALTURA);
  const inverte = skin.aj?.cores === 1;
  const fundo = inverte ? [225, 235, 255] : [24, 64, 200], aceso = inverte ? [24, 64, 200] : [235, 242, 255];
  for (let i = 0; i < tela.px.length; i++) {
    let c = tela.px[i] ? aceso : fundo;
    if (marca?.[i]) c = tela.px[i] ? [255, 205, 70] : [140, 100, 20];
    img.data.set([...c, 255], i * 4);
  }
  ctx.putImageData(img, 0, 0);
}

// ---- Lista e propriedades ----
function resumo(o) {
  const nome = TIPOS[o.e]?.[0] || `"${o.e}" (desconhecido)`;
  return o.e === 'texto' ? `${nome}: ${o.t ?? ''}` : o.e === 'imagem' ? `${nome} ${(o.i ?? 0) + 1}` : nome;
}
function listaElementos() {
  const ul = $('#lista'), lista = elementos();
  ul.replaceChildren();
  $('#vazia').hidden = Array.isArray(lista);
  $('#limpar').hidden = !Array.isArray(lista);
  (lista || []).forEach((o, k) => {
    const botao = (rotulo, titulo, f) => el('button', { type: 'button', textContent: rotulo, title: titulo, ariaLabel: titulo, onclick: (ev) => { ev.stopPropagation(); f(); mudou(); } });
    ul.append(el('li', { className: k === sel ? 'sel' : '', tabIndex: 0, onclick: () => seleciona(k), onkeydown: (ev) => ev.key === 'Enter' && seleciona(k) },
      el('span', { textContent: resumo(o) }),
      botao('↑', 'Subir (desenha antes)', () => k > 0 && (lista.splice(k - 1, 0, ...lista.splice(k, 1)), sel = k - 1)),
      botao('↓', 'Descer (desenha depois, por cima)', () => k < lista.length - 1 && (lista.splice(k + 1, 0, ...lista.splice(k, 1)), sel = k + 1)),
      botao('⧉', 'Duplicar', () => (lista.splice(k + 1, 0, structuredClone(o)), sel = k + 1)),
      botao('✕', 'Apagar', () => (lista.splice(k, 1), sel = -1))));
  });
}
function seleciona(k) {
  sel = k;
  listaElementos();
  propriedades();
  desenha();
}
function propriedades() {
  const caixa = $('#props'), o = elementos()?.[sel];
  caixa.replaceChildren();
  if (!o) {
    caixa.append(el('p', { className: 'dica', textContent: 'Escolha um elemento na lista ou clique nele na tela. Arraste para mover; setas do teclado andam 1 pixel.' }));
    return;
  }
  caixa.append(el('h3', { textContent: resumo(o) }));
  for (const k of [...(TIPOS[o.e]?.[1] || []), 'cor', 'se']) {
    const [rotulo, opcoes] = CAMPOS[k];
    let campo;
    if (opcoes === 'texto') campo = el('input', { type: 'text', value: o[k] ?? '' });
    else if (opcoes || k === 'i') {
      const ops = k === 'i' ? (skin.img || []).map((_, n) => [n, `Imagem ${n + 1}`]) : opcoes;
      campo = el('select', {}, ...ops.map(([v, n]) => el('option', { value: v, textContent: n })));
      campo.value = o[k] ?? padrao(o, k);
    } else campo = el('input', { type: 'number', step: 1, value: o[k] ?? '', placeholder: padrao(o, k) });
    campo.oninput = () => {
      const bruto = campo.value;
      const v = opcoes === 'texto' || (opcoes && typeof opcoes[0][0] === 'string') ? bruto : bruto === '' ? null : Math.round(Number(bruto));
      if (v === null || Number.isNaN(v) || (v === padrao(o, k) && k !== 't')) delete o[k];
      else o[k] = v;
      listaElementos();
      salva();
      desenha();
    };
    caixa.append(el('label', {}, el('span', { textContent: rotulo }), campo));
  }
}
function adiciona(tipo) {
  if (!Array.isArray(skin[aba])) skin[aba] = [];
  skin[aba].push({ e: tipo, ...structuredClone(TIPOS[tipo][2]) });
  sel = skin[aba].length - 1;
  mudou();
}

// ---- Arrastar e teclado na tela ----
function pontoDe(ev) {
  const r = $('#tela').getBoundingClientRect();
  return [Math.floor(((ev.clientX - r.left) / r.width) * LARGURA), Math.floor(((ev.clientY - r.top) / r.height) * ALTURA)];
}
function move(o, dx, dy) {
  o.x = (o.x ?? padrao(o, 'x')) + dx;
  o.y = (o.y ?? padrao(o, 'y')) + dy;
  if (o.e === 'linha') {
    o.x2 = (o.x2 ?? 0) + dx;
    o.y2 = (o.y2 ?? 0) + dy;
  }
}
let arrasto = null;
function ligaTela() {
  const c = $('#tela');
  c.onpointerdown = (ev) => {
    const lista = elementos();
    if (!Array.isArray(lista)) return;
    const [x, y] = pontoDe(ev), e = estado();
    let achou = -1;
    for (let k = lista.length - 1; k >= 0 && achou < 0; k--) {
      const px = pixelsDe(lista[k], e);
      for (let dy = -2; dy <= 2 && achou < 0; dy++)
        for (let dx = -2; dx <= 2; dx++) {
          const xx = x + dx, yy = y + dy;
          if (xx >= 0 && xx < LARGURA && yy >= 0 && yy < ALTURA && px[yy * LARGURA + xx]) achou = k;
        }
    }
    if (achou < 0) return seleciona(-1);
    seleciona(achou);
    arrasto = [x, y];
    c.setPointerCapture(ev.pointerId);
  };
  c.onpointermove = (ev) => {
    if (!arrasto) return;
    const [x, y] = pontoDe(ev);
    if (x === arrasto[0] && y === arrasto[1]) return;
    move(elementos()[sel], x - arrasto[0], y - arrasto[1]);
    arrasto = [x, y];
    propriedades();
    salva();
    desenha();
  };
  c.onpointerup = c.onpointercancel = () => (arrasto = null);
  c.onkeydown = (ev) => {
    const o = elementos()?.[sel];
    if (!o) return;
    const d = { ArrowLeft: [-1, 0], ArrowRight: [1, 0], ArrowUp: [0, -1], ArrowDown: [0, 1] }[ev.key];
    if (d) move(o, ...d);
    else if (ev.key === 'Delete') (elementos().splice(sel, 1), sel = -1);
    else return;
    ev.preventDefault();
    mudou();
  };
}

// ---- Imagens ----
function imagensLista() {
  const ul = $('#imagens');
  ul.replaceChildren();
  (skin.img || []).forEach((im, k) => {
    const c = el('canvas', { width: im.w, height: im.h, title: `${im.w}×${im.h}` });
    const t = new Tela({ '6x10': { asc: 0, desc: 0, alto: 0, g: {} } });
    const ims = imagensDe({ img: [im] });
    if (ims[0]) t.drawXBM(0, 0, im.w, im.h, ims[0].bits);
    const d = c.getContext('2d').createImageData(im.w, im.h);
    for (let y = 0; y < im.h; y++)
      for (let x = 0; x < im.w; x++) d.data.set(t.px[y * LARGURA + x] ? [235, 242, 255, 255] : [24, 64, 200, 255], (y * im.w + x) * 4);
    c.getContext('2d').putImageData(d, 0, 0);
    ul.append(el('li', {}, c, el('span', { textContent: `Imagem ${k + 1} (${im.w}×${im.h})` }),
      el('button', { type: 'button', textContent: '✕', title: 'Apagar', ariaLabel: `Apagar imagem ${k + 1}`, onclick: () => apagaImagem(k) })));
  });
  $('#addImagem').disabled = (skin.img || []).length >= 4;
}
function apagaImagem(k) {
  skin.img.splice(k, 1);
  if (!skin.img.length) delete skin.img;
  for (const lista of [skin.relogio, skin.player]) for (const o of lista || []) if (o.e === 'imagem' && (o.i ?? 0) > k) o.i--;
  mudou();
}
// Foto → 1 bit: claro/escuro pelo limiar, com pontilhado (Floyd–Steinberg) se quiser.
function converte(fonte, w, h, limiar, pontilha, inverte) {
  const c = el('canvas', { width: w, height: h }), ctx = c.getContext('2d');
  ctx.drawImage(fonte, 0, 0, w, h);
  const d = ctx.getImageData(0, 0, w, h).data, lum = new Float32Array(w * h);
  for (let i = 0; i < w * h; i++) lum[i] = d[i * 4 + 3] < 128 ? 255 : 0.299 * d[i * 4] + 0.587 * d[i * 4 + 1] + 0.114 * d[i * 4 + 2];
  const porLinha = (w + 7) >> 3, bits = new Uint8Array(porLinha * h);
  for (let y = 0; y < h; y++)
    for (let x = 0; x < w; x++) {
      const i = y * w + x, escuro = lum[i] < limiar;
      if (pontilha) {
        const erro = lum[i] - (escuro ? 0 : 255);
        if (x + 1 < w) lum[i + 1] += (erro * 7) / 16;
        if (y + 1 < h) {
          if (x > 0) lum[i + w - 1] += (erro * 3) / 16;
          lum[i + w] += (erro * 5) / 16;
          if (x + 1 < w) lum[i + w + 1] += erro / 16;
        }
      }
      if (escuro !== inverte) bits[y * porLinha + (x >> 3)] |= 1 << (x & 7); // o escuro acende
    }
  return { w, h, b: btoa(String.fromCharCode(...bits)) };
}
function ligaImagens() {
  const dlg = $('#dlgImagem');
  let fonte = null, nova = null;
  const atualiza = () => {
    if (!fonte) return;
    let w = Math.max(1, Math.min(LARGURA, Number($('#imgW').value) || LARGURA));
    let h = Math.max(1, Math.round((fonte.height / fonte.width) * w));
    if (h > ALTURA) {
      h = ALTURA;
      w = Math.max(1, Math.min(LARGURA, Math.round((fonte.width / fonte.height) * h)));
    }
    nova = converte(fonte, w, h, Number($('#imgLimiar').value), $('#imgPontilha').checked, $('#imgInverte').checked);
    const t = new Tela({ '6x10': { asc: 0, desc: 0, alto: 0, g: {} } });
    t.drawXBM(0, 0, w, h, imagensDe({ img: [nova] })[0].bits);
    const ctx = $('#imgPrevia').getContext('2d'), d = ctx.createImageData(LARGURA, ALTURA);
    for (let i = 0; i < t.px.length; i++) d.data.set(t.px[i] ? [235, 242, 255, 255] : [24, 64, 200, 255], i * 4);
    ctx.putImageData(d, 0, 0);
    $('#imgTam').textContent = `${w}×${h} px`;
  };
  $('#addImagem').onclick = () => {
    fonte = nova = null;
    $('#imgArquivo').value = '';
    $('#imgPrevia').getContext('2d').clearRect(0, 0, LARGURA, ALTURA);
    $('#imgTam').textContent = '';
    dlg.showModal();
  };
  $('#imgArquivo').onchange = async () => {
    const f = $('#imgArquivo').files[0];
    if (!f) return;
    fonte = await createImageBitmap(f);
    $('#imgW').value = Math.min(LARGURA, fonte.width);
    atualiza();
  };
  for (const id of ['#imgW', '#imgLimiar', '#imgPontilha', '#imgInverte']) $(id).oninput = atualiza;
  $('#imgUsar').onclick = (ev) => {
    if (!nova) return ev.preventDefault();
    (skin.img ||= []).push(nova);
    const lista = Array.isArray(skin[aba]) ? skin[aba] : (skin[aba] = []);
    lista.push({ e: 'imagem', x: 0, y: 0, i: skin.img.length - 1 });
    sel = lista.length - 1;
    mudou();
  };
}

// ---- Predefinição (ajustes que o arquivo liga) ----
function ajustesForm() {
  const caixa = $('#ajustes');
  caixa.replaceChildren();
  for (const [grupo, itens] of AJUSTES) {
    const fs = el('fieldset', {}, el('legend', { textContent: grupo }));
    for (const [k, nome, valores] of itens) {
      const s = el('select', {}, el('option', { value: '', textContent: '— não muda —' }), ...valores.map((v, n) => el('option', { value: n, textContent: v })));
      s.value = skin.aj?.[k] ?? '';
      s.onchange = () => {
        if (s.value === '') delete skin.aj?.[k];
        else (skin.aj ||= {})[k] = Number(s.value);
        if (skin.aj && !Object.keys(skin.aj).length) delete skin.aj;
        mudou(false);
      };
      fs.append(el('label', {}, el('span', { textContent: nome }), s));
    }
    caixa.append(fs);
  }
}

// ---- Amostra ----
function preencheAmostra() {
  const a = amostra, d = a.data;
  const local = new Date(d.getTime() - d.getTimezoneOffset() * 60000).toISOString().slice(0, 19);
  const v = { amTitulo: a.titulo, amArtista: a.artista, amFrase: a.frase, amPos: Math.round(a.pos / 1000), amDur: Math.round(a.dur / 1000),
    amVol: Math.round(a.vol * 100), amBat: a.batTela, amCel: a.batCel, amLyr: a.lyr, amHora: local };
  for (const [id, x] of Object.entries(v)) $('#' + id).value = x;
  $('#amTocando').checked = a.tocando;
  $('#amVolume').checked = a.mostraVolume;
}
function ligaAmostra() {
  const le = () => {
    const a = amostra;
    a.titulo = $('#amTitulo').value;
    a.artista = $('#amArtista').value;
    a.frase = $('#amFrase').value;
    a.pos = (Number($('#amPos').value) || 0) * 1000;
    a.dur = (Number($('#amDur').value) || 0) * 1000;
    a.vol = (Number($('#amVol').value) || 0) / 100;
    a.batTela = $('#amBat').value === '' ? -1 : Number($('#amBat').value);
    a.batCel = $('#amCel').value === '' ? -1 : Number($('#amCel').value);
    a.lyr = $('#amLyr').value;
    a.tocando = $('#amTocando').checked;
    a.mostraVolume = $('#amVolume').checked;
    const d = new Date($('#amHora').value);
    if (!Number.isNaN(d.getTime())) a.data = d;
    desenha();
  };
  for (const c of document.querySelectorAll('#amostra input, #amostra select:not(#amEscolha)')) c.oninput = le;
  const s = $('#amEscolha');
  s.replaceChildren(...amostras.map((a, k) => el('option', { value: k, textContent: `${k + 1}: ${a.titulo}` })));
  s.onchange = () => {
    usaAmostra(amostras[s.value]);
    desenha();
  };
  $('#animar').onchange = () => {
    const minha = ++animacao; // desligou e ligou de novo: só a última roda
    let antes = performance.now(), seg = 0;
    const passo = (agora) => {
      if (!$('#animar').checked || minha !== animacao) return;
      const dt = agora - antes;
      antes = agora;
      amostra.ms += dt;
      if (amostra.tocando) amostra.pos += dt;
      seg += dt;
      if (seg >= 1000) {
        amostra.data = new Date(amostra.data.getTime() + Math.floor(seg / 1000) * 1000);
        seg %= 1000;
        preencheAmostra();
      }
      desenha();
      setTimeout(() => requestAnimationFrame(passo), 90); // a tela redesenha umas 10 vezes por segundo
    };
    requestAnimationFrame(passo);
  };
}

// ---- Arquivo ----
function bytes() { return new TextEncoder().encode(JSON.stringify(skin)).length; }
// O que impede a tela (e o app) de usar o arquivo.
function problemas(s) {
  const p = [];
  if (s?.bk !== 1) p.push('falta "bk": 1');
  if (s.img !== undefined && (!Array.isArray(s.img) || s.img.length > 4)) p.push('até 4 imagens');
  imagensDe(s).forEach((im, k) => im || p.push(`imagem ${k + 1} inválida`));
  for (const q of ['relogio', 'player'])
    for (const o of Array.isArray(s[q]) ? s[q] : []) if (!TIPOS[o?.e]) p.push(`elemento desconhecido: ${JSON.stringify(o?.e ?? o)}`);
  const n = new TextEncoder().encode(JSON.stringify(s)).length;
  if (n > LIMITE) p.push(`${n} bytes: a tela aceita até ${LIMITE}`);
  return p;
}
function abre(s, origem) {
  if (!s || typeof s !== 'object' || s.bk !== 1) return aviso(`${origem}: não é um arquivo de personalização (.bktela.json)`);
  const temAlgo = ['relogio', 'player', 'img'].some((k) => skin?.[k]?.length);
  if (temAlgo && !confirm(`${origem}: o desenho atual se perde (baixe antes). Continuar?`)) return;
  skin = s;
  sel = -1;
  mudou();
  aviso(`${origem} aberto.`);
}
function aviso(t) { $('#aviso').textContent = t; }
function salva() { localStorage.setItem('bktela-editor', JSON.stringify(skin)); }
function mudou(tudo = true) {
  imagens = imagensDe(skin);
  if (tudo) {
    listaElementos();
    propriedades();
    imagensLista();
  }
  ajustesForm();
  $('#nome').value = skin.nome || '';
  const n = bytes(), p = problemas(skin);
  $('#tamanho').value = Math.min(n, LIMITE);
  $('#tamanhoTxt').textContent = `${n} de ${LIMITE} bytes`;
  $('#tamanhoTxt').className = n > LIMITE ? 'ruim' : '';
  $('#problemas').textContent = p.length ? 'Falta arrumar: ' + p.join('; ') : '';
  salva();
  desenha();
}
function ligaArquivo() {
  $('#nome').oninput = () => {
    skin.nome = $('#nome').value;
    salva();
  };
  $('#novo').onclick = () => abre({ bk: 1, nome: 'Minha tela' }, 'Novo');
  $('#abrir').onchange = async () => {
    const f = $('#abrir').files[0];
    if (!f) return;
    try {
      abre(JSON.parse(await f.text()), f.name);
    } catch {
      aviso(`${f.name}: não é JSON`);
    }
    $('#abrir').value = '';
  };
  $('#exemplos').append(...EXEMPLOS.map((n) => el('option', { value: n, textContent: n })));
  $('#exemplos').onchange = async () => {
    const n = $('#exemplos').value;
    $('#exemplos').value = '';
    if (n) abre(await (await fetch(`../exemplos/${n}.bktela.json`)).json(), `Exemplo "${n}"`);
  };
  $('#baixar').onclick = () => {
    const nome = (skin.nome || 'tela').normalize('NFD').replace(/[̀-ͯ]/g, '').replace(/[^\w-]+/g, '-').toLowerCase();
    const a = el('a', { href: URL.createObjectURL(new Blob([JSON.stringify(skin)], { type: 'application/json' })), download: `${nome}.bktela.json` });
    a.click();
    URL.revokeObjectURL(a.href);
  };
  $('#copiar').onclick = async () => {
    await navigator.clipboard.writeText(JSON.stringify(skin));
    aviso('Copiado: cole no app em "Colar texto".');
  };
  for (const b of document.querySelectorAll('[role=tab]'))
    b.onclick = () => {
      aba = b.dataset.aba;
      sel = -1;
      for (const o of document.querySelectorAll('[role=tab]')) o.setAttribute('aria-selected', o === b);
      mudou();
    };
  $('#adicionar').append(...Object.entries(TIPOS).map(([k, [n]]) => el('option', { value: k, textContent: n })));
  $('#adicionar').onchange = () => {
    const t = $('#adicionar').value;
    $('#adicionar').value = '';
    if (t === 'imagem' && !(skin.img || []).length) return $('#addImagem').click();
    if (t) adiciona(t);
  };
  $('#limpar').onclick = () => confirm('Voltar esta tela para a padrão? Os elementos dela se apagam.') && (delete skin[aba], sel = -1, mudou());
}

// ---- Começo ----
const [fontes, lista] = await Promise.all([fetch('fontes.json').then((r) => r.json()), fetch('../testes/amostra.json').then((r) => r.json())]);
const f = carregaFontes(fontes);
tela = new Tela(f);
rascunho = new Tela(f);
amostras = lista;
usaAmostra(amostras[0]);
try {
  skin = JSON.parse(localStorage.getItem('bktela-editor'));
} catch {}
if (skin?.bk !== 1) skin = { bk: 1, nome: 'Minha tela' };
ligaArquivo();
ligaTela();
ligaImagens();
ligaAmostra();
mudou();
const exemplo = new URLSearchParams(location.search).get('exemplo'); // link direto: editor/?exemplo=faixa
if (EXEMPLOS.includes(exemplo)) abre(await (await fetch(`../exemplos/${exemplo}.bktela.json`)).json(), `Exemplo "${exemplo}"`);
