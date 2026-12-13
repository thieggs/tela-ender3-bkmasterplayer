// Desenha um arquivo de personalização igual à tela: tradução de tela_knob/skin.h e dos
// desenhos do U8g2 (linha, círculo, caixa), com as letras de fontes.json (os pixels das
// fontes do firmware). testes/teste_editor.mjs confere com os quadros do firmware.
// Usado pelo editor (index.html) e pelo teste no Node.

export const LARGURA = 128, ALTURA = 64;
const f32 = Math.fround;

// ---- A tela (o U8g2 com fonte e imagem transparentes) ----
export class Tela {
  constructor(fontes) {
    this.fontes = fontes;
    this.px = new Uint8Array(LARGURA * ALTURA);
    this.cor = 1;
    this.gx = 0; // u8g2->glyph_x_offset: fica da última letra medida
    this.setMaxClipWindow();
    this.setFont('6x10');
  }
  clear() { this.px.fill(0); }
  setDrawColor(c) { this.cor = c; }
  setClipWindow(x0, y0, x1, y1) { // o U8g2 corta a janela pela tela
    this.clip = [Math.max(x0 & 0xffff, 0), Math.max(y0 & 0xffff, 0), Math.min(x1 & 0xffff, LARGURA), Math.min(y1 & 0xffff, ALTURA)];
  }
  setMaxClipWindow() { this.clip = [0, 0, LARGURA, ALTURA]; }
  setFont(nome) { this.fonte = this.fontes[nome] || this.fontes['6x10']; }
  getAscent() { return this.fonte.asc; }
  getDescent() { return this.fonte.desc; }
  getMaxCharHeight() { return this.fonte.alto; }
  // As coordenadas do U8g2 são de 16 bits sem sinal: negativo dá a volta (e some).
  drawPixel(x, y) {
    x &= 0xffff;
    y &= 0xffff;
    const [x0, y0, x1, y1] = this.clip;
    if (x < x0 || x >= x1 || y < y0 || y >= y1) return;
    const i = y * LARGURA + x;
    this.px[i] = this.cor === 2 ? this.px[i] ^ 1 : this.cor;
  }
  // u8g2_IsIntersection: a caixa [x0, x1) × [y0, y1) toca a janela? (com a volta dos 16 bits)
  cruza(x0, y0, x1, y1) {
    const arvore = (a0, a1, v0, v1) => {
      v0 &= 0xffff;
      v1 &= 0xffff;
      return v0 < a1 ? v1 > a0 || v0 > v1 : v1 > a0 && v0 > v1;
    };
    const [cx0, cy0, cx1, cy1] = this.clip;
    return arvore(cy0, cy1, y0, y1) && arvore(cx0, cx1, x0, x1);
  }
  drawHLine(x, y, w) { for (let i = 0; i < w; i++) this.drawPixel(x + i, y); }
  drawVLine(x, y, h) { for (let i = 0; i < h; i++) this.drawPixel(x, y + i); }
  drawBox(x, y, w, h) {
    if (!this.cruza(x, y, x + w, y + h)) return;
    for (let j = 0; j < h; j++) this.drawHLine(x, y + j, w); }
  drawFrame(x, y, w, h) { // u8g2_DrawFrame
    const x0 = x;
    if (!this.cruza(x, y, x + w, y + h)) return;
    this.drawHLine(x, y, w);
    if (h >= 2) {
      h -= 2;
      y++;
      if (h > 0) {
        this.drawVLine(x, y, h);
        this.drawVLine(x + w - 1, y, h);
        y += h;
      }
      this.drawHLine(x0, y, w);
    }
  }
  drawLine(x1, y1, x2, y2) { // u8g2_DrawLine
    let dx = Math.abs(x2 - x1), dy = Math.abs(y2 - y1), troca = false, t;
    if (dy > dx) {
      troca = true;
      t = dx; dx = dy; dy = t;
      t = x1; x1 = y1; y1 = t;
      t = x2; x2 = y2; y2 = t;
    }
    if (x1 > x2) {
      t = x1; x1 = x2; x2 = t;
      t = y1; y1 = y2; y2 = t;
    }
    let err = dx >> 1, y = y1;
    const passo = y2 > y1 ? 1 : -1;
    for (let x = x1; x <= x2; x++) {
      if (troca) this.drawPixel(y, x); else this.drawPixel(x, y);
      err -= dy;
      if (err < 0) {
        y += passo;
        err += dx;
      }
    }
  }
  #circulo(x0, y0, r, secao) { // u8g2_draw_circle / u8g2_draw_disc
    let f = 1 - r, ddx = 1, ddy = -2 * r, x = 0, y = r;
    secao(x, y);
    while (x < y) {
      if (f >= 0) {
        y--;
        ddy += 2;
        f += ddy;
      }
      x++;
      ddx += 2;
      f += ddx;
      secao(x, y);
    }
  }
  drawCircle(x0, y0, r) {
    if (!this.cruza(x0 - r, y0 - r, x0 + r + 1, y0 + r + 1)) return;
    this.#circulo(x0, y0, r, (x, y) => {
      this.drawPixel(x0 + x, y0 - y); this.drawPixel(x0 + y, y0 - x);
      this.drawPixel(x0 - x, y0 - y); this.drawPixel(x0 - y, y0 - x);
      this.drawPixel(x0 + x, y0 + y); this.drawPixel(x0 + y, y0 + x);
      this.drawPixel(x0 - x, y0 + y); this.drawPixel(x0 - y, y0 + x);
    });
  }
  drawDisc(x0, y0, r) {
    if (!this.cruza(x0 - r, y0 - r, x0 + r + 1, y0 + r + 1)) return;
    this.#circulo(x0, y0, r, (x, y) => {
      this.drawVLine(x0 + x, y0 - y, y + 1); this.drawVLine(x0 + y, y0 - x, x + 1);
      this.drawVLine(x0 - x, y0 - y, y + 1); this.drawVLine(x0 - y, y0 - x, x + 1);
      this.drawVLine(x0 + x, y0, y + 1); this.drawVLine(x0 + y, y0, x + 1);
      this.drawVLine(x0 - x, y0, y + 1); this.drawVLine(x0 - y, y0, x + 1);
    });
  }
  drawXBM(x, y, w, h, bits) {
    const porLinha = (w + 7) >> 3;
    if (!this.cruza(x, y, x + w, y + h)) return;
    for (let j = 0; j < h; j++)
      for (let i = 0; i < w; i++) if ((bits[j * porLinha + (i >> 3)] >> (i & 7)) & 1) this.drawPixel(x + i, y + j);
  }
  // u8x8_utf8_next: "\n" e "\0" acabam o texto; a letra é de 16 bits.
  #letras(s) {
    const fim = s.search(/[\n\0]/);
    return Array.from(fim < 0 ? s : s.slice(0, fim), (c) => this.fonte.g[c.codePointAt(0) & 0xffff]);
  }
  drawUTF8(x, y, s) {
    for (const g of this.#letras(s)) {
      if (!g) continue; // o U8g2 não anda numa letra que a fonte não tem
      for (const [dx, dy] of g.pontos) this.drawPixel(x + dx, y + dy);
      x += g.avanco;
    }
  }
  // u8g2_string_width (com U8G2_BALANCED_STR_WIDTH_CALCULATION): a última letra conta pela
  // largura dela, não pelo avanço, e o recuo da primeira entra também.
  getUTF8Width(s) {
    let w = 0, dx = 0, gw = 0, inicial = null;
    for (const g of this.#letras(s)) {
      if (g) {
        dx = g.avanco;
        gw = g.largura;
        this.gx = g.desloc;
      } else dx = 0;
      if (inicial === null) inicial = this.gx;
      w += dx;
    }
    if (gw !== 0) {
      w += gw + this.gx - dx;
      if (inicial > 0) w += inicial;
    }
    return w & 0xffff;
  }
}

// fontes.json (de testes/teste_skin.sh --fontes) → letras com a lista de pontos acesos.
export function carregaFontes(json) {
  const fontes = {};
  for (const [nome, f] of Object.entries(json)) {
    const g = {};
    for (const [cp, v] of Object.entries(f.g)) {
      const [avanco, largura, desloc, ox, oy, w, h, hex] = v;
      const pontos = [];
      if (hex) {
        const porLinha = Math.ceil(w / 4);
        for (let j = 0; j < h; j++)
          for (let i = 0; i < w; i++)
            if ((parseInt(hex[j * porLinha + (i >> 2)], 16) >> (3 - (i & 3))) & 1) pontos.push([ox + i, oy + j]);
      }
      g[cp] = { avanco, largura, desloc, pontos };
    }
    fontes[nome] = { asc: f.asc, desc: f.desc, alto: f.alto, g };
  }
  return fontes;
}

// ---- O skin.h ----
export const DIAS = ['dom', 'seg', 'ter', 'qua', 'qui', 'sex', 'sáb'];
export const DIAS_LONGOS = ['domingo', 'segunda', 'terça', 'quarta', 'quinta', 'sexta', 'sábado'];
export const MESES = ['jan', 'fev', 'mar', 'abr', 'mai', 'jun', 'jul', 'ago', 'set', 'out', 'nov', 'dez'];
export const FONTES = ['4x6', '5x7', '6x10', '7x13b', '7seg', 'lisa18', 'lisa24', 'lisa28', 'lisa32', 'lisa42'];
const div = (a, b) => Math.trunc(a / b); // divisão inteira do C

export function bateriasEm(t, direita, base, tb, tc) {
  t.setFont('4x6');
  let x = direita;
  if (tb >= 0) {
    const s = String(tb);
    x -= t.getUTF8Width(s);
    t.drawUTF8(x, base, s);
    x -= 10;
    t.drawFrame(x, base - 5, 8, 5);
    t.drawBox(x + 8, base - 4, 1, 3);
    t.drawBox(x + 1, base - 4, div(6 * tb + 50, 100), 3);
  }
  if (tc >= 0) {
    const s = String(tc);
    if (x < direita) x -= 3;
    x -= t.getUTF8Width(s);
    t.drawUTF8(x, base, s);
    x -= 5;
    t.drawFrame(x, base - 6, 4, 6);
    t.drawPixel(x + 1, base - 2);
  }
  return direita - x;
}

const RISCO = [[0, -2], [1, -1], [2, 0], [1, 1], [0, 2], [-1, 1], [-2, 0], [-1, -1]];
export function discoEm(t, cx, cy, r, gira, ms) {
  const d = RISCO[gira ? Math.floor(ms / 250) % 8 : 0];
  t.drawDisc(cx, cy, r);
  t.setDrawColor(0);
  t.drawPixel(cx, cy);
  t.drawLine(cx + div(d[0] * (r - 1), 4), cy + div(d[1] * (r - 1), 4), cx + div(d[0] * (r - 1), 2), cy + div(d[1] * (r - 1), 2));
  t.setDrawColor(1);
}

// Golfinho de 16x12 subindo, no alto e descendo (XBM: bit 0 = pixel da esquerda).
const GOLFINHO = [
  [0x00, 0xc0, 0x00, 0x70, 0x30, 0x78, 0x60, 0x7f, 0xc0, 0x7f, 0xe0, 0x3f, 0xf0, 0x1f, 0xf8, 0x17, 0xfc, 0x10, 0x7d, 0x00, 0x0e, 0x00, 0x05, 0x00],
  [0x00, 0x00, 0x00, 0x00, 0x80, 0x01, 0xc0, 0x01, 0xf1, 0x1f, 0xfb, 0x7f, 0xfe, 0xff, 0xf3, 0x3f, 0x01, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00],
  [0x05, 0x00, 0x0e, 0x00, 0x7d, 0x0c, 0xf8, 0x0d, 0xf0, 0x1f, 0xe0, 0x3f, 0xc0, 0x7f, 0x80, 0x7f, 0x00, 0x7d, 0x00, 0x79, 0x00, 0x70, 0x00, 0xc0],
];

// Onda da água (0 a 2 px abaixo da superfície) na coluna [c].
function ondaEm(c, pos) {
  const q = (c + div(pos, 50)) % 12;
  return div(q < 6 ? q : 12 - q, 3);
}

// Um dígito hexadecimal do espectro (0 a 15; outra coisa vale 0).
function nivelHex(c) { return c >= '0' && c <= '9' ? c.charCodeAt(0) - 48 : c >= 'a' && c <= 'f' ? c.charCodeAt(0) - 87 : 0; }

// Música sem letra (ajuste "Sem letra"): barras de som ou um golfinho pulando nas ondas.
// As barras seguem o espectro que o app mede no som que toca ([e.vz]); sem ele (app antigo,
// música tocando em outro aparelho), e o golfinho sempre, andam com a posição da música e
// param na pausa. Só pontos e caixas: valem na cor do elemento, como o resto.
function semLetraEm(t, e, x, y, w, h) {
  const pos = e.pos;
  if (e.semLetra === 1) {
    const n = div(w, 6), x0 = x + div(w - n * 6 + 2, 2);
    const k = div(pos, 120);
    const vz = typeof e.vz === 'string' ? e.vz : '';
    const real = vz.length === 16;
    for (let i = 0; i < n; i++) {
      // Duas ondas triangulares de velocidades diferentes por barra: sobe e desce sem padrão.
      let a = (k * (i * 7 % 5 + 2) + i * 11) % 32, b = (k * (i * 3 % 4 + 1) + i * 5) % 22;
      a = a < 16 ? a : 31 - a;
      b = b < 11 ? b : 21 - b;
      const alto = !e.tocando ? 1 : real ? 1 + div(nivelHex(vz[div(i * 16, n)]) * (h - 2), 15) : 1 + div((a + b) * (h - 2), 25);
      t.drawBox(x0 + i * 6, y + h - alto, 4, alto);
    }
    return;
  }
  const agua = y + h - 4, vao = w - 16;
  if (vao < 1 || h < 16) return;
  // Pulos inteiros na largura: some embaixo d'água na volta, sem pular de lado.
  const pulos = div(vao, 48) ? div(vao, 48) : 1, L = div(vao, pulos);
  const s = div(pos, 30) % (pulos * L), p = s % L;
  const topo = agua - div((h - 5) * 4 * p * (L - p), L * L);  // no alto, 1 px abaixo da caixa
  const g = GOLFINHO[div(p * 3, L)];
  for (let c = 0; c < w; c++) t.drawPixel(x + c, agua + ondaEm(c, pos));
  for (let j = 0; j < 12; j++)
    for (let i = 0; i < 16; i++)
      if (((g[j * 2 + (i >> 3)] >> (i & 7)) & 1) && topo + j < agua + ondaEm(s + i, pos)) t.drawPixel(x + s + i, topo + j);
}

function linhasQueCabem(t, h, teto) {
  const alto = t.getMaxCharHeight() + 1;
  const n = div(h + (alto >> 1), alto);
  return n < 1 ? 1 : n > teto ? teto : n;
}

// texto.h: só o latino (os editores não têm as fontes de russo, japonês e coreano).
function cabeAte(t, letras, largura) {
  let w = 0;
  for (let i = 0; i < letras.length; i++) {
    w += t.getUTF8Width(letras[i]);
    if (w > largura) return i ? i : 1;
  }
  return letras.length;
}
function quebra(t, s, max, largura) {
  const letras = Array.from(s), linhas = [];
  let atual = [], i = 0;
  while (i <= letras.length && linhas.length < max) {
    let fim = letras.indexOf(' ', i);
    if (fim < 0) fim = letras.length;
    let palavra = letras.slice(i, fim);
    i = fim + 1;
    const teste = atual.length ? [...atual, ' ', ...palavra] : palavra;
    if (t.getUTF8Width(teste.join('')) <= largura) {
      atual = teste;
      continue;
    }
    if (atual.length) linhas.push(atual.join(''));
    while (linhas.length < max && t.getUTF8Width(palavra.join('')) > largura) {
      const corte = cabeAte(t, palavra, largura);
      linhas.push(palavra.slice(0, corte).join(''));
      palavra = palavra.slice(corte);
    }
    atual = palavra;
  }
  if (linhas.length < max && atual.length) linhas.push(atual.join(''));
  return linhas;
}

export function letraNaCaixa(t, e, x, y, w, h) {
  t.setFont('6x10');
  if (e.mostraVolume) {
    const s = `Volume ${Math.trunc(f32(f32(f32(e.vol) * 100) + 0.5))}%`;
    const bw = w - 8 < 100 ? w - 8 : 100;
    t.drawUTF8(x + div(w - t.getUTF8Width(s), 2), y + 11, s);
    t.drawFrame(x + div(w - bw, 2), y + 17, bw, 8);
    t.drawBox(x + div(w - bw, 2), y + 17, Math.trunc(f32(f32(e.vol) * bw)), 8);
    return;
  }
  if (e.lyr !== 'sync') {
    if (e.semLetra && e.lyr !== 'wait') { // "none" e "plain": não há frase para mostrar
      semLetraEm(t, e, x, y, w, h);
      return;
    }
    const m = e.lyr === 'plain' ? 'letra sem sincronia' : e.lyr === 'wait' ? 'buscando letra...' : 'sem letra';
    t.drawUTF8(x + div(w - t.getUTF8Width(m), 2), y + div(h - 2, 2), m);
    return;
  }
  const texto = e.frase.length ? e.frase : '~ ~ ~';
  let f = e.letra === 2 ? '5x7' : '6x10';
  t.setFont(f);
  let linhas = quebra(t, texto, 4, w);
  if (e.letra === 0 && linhas.length > linhasQueCabem(t, h, 3)) {
    f = '5x7';
    t.setFont(f);
    linhas = quebra(t, texto, 4, w);
  }
  linhas = linhas.slice(0, linhasQueCabem(t, h, f === '6x10' ? 3 : 4));
  const alto = t.getMaxCharHeight() + 1;
  const bloco = (linhas.length - 1) * alto + t.getAscent() - t.getDescent();
  const topo = y + div(h - bloco, 2) + t.getAscent();
  linhas.forEach((l, k) => t.drawUTF8(x + div(w - t.getUTF8Width(l), 2), topo + k * alto, l));
}

// Imagens do arquivo (base64 de XBM) como a tela guarda: inválida fica vazia, no lugar dela.
function base64(s) {
  const out = [];
  let acc = 0, bits = 0;
  for (const c of s) {
    if (c === '=') break;
    const v = 'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/'.indexOf(c);
    if (v < 0) return null;
    acc = ((acc << 6) | v) & 0xffffff;
    bits += 6;
    if (bits >= 8) {
      bits -= 8;
      out.push((acc >> bits) & 0xff);
    }
  }
  return Uint8Array.from(out);
}
export function imagensDe(skin) {
  return (Array.isArray(skin?.img) ? skin.img.slice(0, 4) : []).map((o) => {
    const w = Number.isInteger(o?.w) ? o.w : 0, h = Number.isInteger(o?.h) ? o.h : 0;
    const bits = typeof o?.b === 'string' ? base64(o.b) : null;
    if (w < 1 || w > 128 || h < 1 || h > 64 || !bits || bits.length !== ((w + 7) >> 3) * h) return null;
    return { w, h, bits };
  });
}

const SEN_QUARTO = [0, 105, 208, 309, 407, 500, 588, 669, 743, 809, 866, 914, 951, 978, 995, 1000];
function sen60(i) {
  i = ((i % 60) + 60) % 60;
  return i <= 15 ? SEN_QUARTO[i] : i <= 30 ? SEN_QUARTO[30 - i] : i <= 45 ? -SEN_QUARTO[i - 30] : -SEN_QUARTO[60 - i];
}
const escala = (l, v) => div(l * v + (v >= 0 ? 500 : -500), 1000);
function linhaSkin(t, x1, y1, x2, y2) { if (x1 >= 0 && y1 >= 0 && x2 >= 0 && y2 >= 0) t.drawLine(x1, y1, x2, y2); }
function ponteiro(t, cx, cy, p, l, grosso) {
  const s = sen60(p), c = sen60(p + 15);
  const px = cx + escala(l, s), py = cy - escala(l, c), ux = escala(1, c), uy = escala(1, s);
  for (let k = 0; k < grosso; k++) {
    const o = k - (grosso >> 1);
    linhaSkin(t, cx + o * ux, cy + o * uy, px + o * ux, py + o * uy);
  }
}

const dois = (n) => String(n).padStart(2, '0');
const tempo = (ms) => {
  const s = Math.trunc(ms / 1000);
  return `${Math.trunc(s / 60)}:${dois(s % 60)}`;
};
export const MARCADORES = ['HH', 'H', 'MM', 'SS', 'dd', 'd', 'mm', 'aaaa', 'dia', 'DIA', 'mes', 'titulo', 'artista', 'pos', 'dur', 'rest', 'vol', 'bat', 'cel'];
export function textoSkin(t, e) {
  const h = e.hora;
  const valor = {
    HH: () => dois(h.hora), H: () => String(h.hora), MM: () => dois(h.min), SS: () => dois(h.seg),
    dd: () => dois(h.dia), d: () => String(h.dia), mm: () => dois(h.mes), aaaa: () => String(h.ano),
    dia: () => DIAS[h.semana % 7], DIA: () => DIAS_LONGOS[h.semana % 7], mes: () => MESES[(h.mes - 1) % 12],
    titulo: () => e.titulo, artista: () => e.artista, pos: () => tempo(e.pos), dur: () => tempo(e.dur),
    rest: () => '-' + tempo(e.dur > e.pos ? e.dur - e.pos : 0), vol: () => String(Math.trunc(f32(f32(f32(e.vol) * 100) + 0.5))),
    bat: () => (e.batTela >= 0 ? String(e.batTela) : ''), cel: () => (e.batCel >= 0 ? String(e.batCel) : ''),
  };
  let out = '';
  for (let i = 0; i < t.length;) {
    const fim = t[i] === '{' ? t.indexOf('}', i) : -1;
    const k = fim > 0 && fim - i <= 9 ? t.slice(i + 1, fim) : null;
    if (k !== null && Object.hasOwn(valor, k)) {
      out += valor[k]();
      i = fim + 1;
    } else out += t[i++];
  }
  return out;
}

const numero = (o, k, p) => (Number.isInteger(o[k]) && o[k] >= -(2 ** 31) && o[k] < 2 ** 31 ? o[k] : p);
const positivo = (v) => (v < 0 ? 0 : v);
const naoLatino = /[Ѐ-ӿᄀ-ᇿ　-鿿가-힯＀-￯]/;

function textoEm(t, o, e) {
  const s = textoSkin(typeof o.t === 'string' ? o.t : '', e);
  t.setFont(naoLatino.test(s) ? '6x10' : typeof o.f === 'string' ? o.f : '6x10');
  let x = numero(o, 'x', 0);
  const y = numero(o, 'y', 10), w = numero(o, 'w', 0);
  const larg = t.getUTF8Width(s);
  const ajuste = o.al === 'c' ? 1 : o.al === 'd' ? 2 : 0;
  if (w > 0 && larg > w) {
    const ciclo = larg + 30, d = Math.floor(e.ms / e.msPorPx) % ciclo;
    t.setClipWindow(x < 0 ? 0 : x, 0, x + w, 64);
    t.drawUTF8(x - d, y, s);
    t.drawUTF8(x - d + ciclo, y, s);
    t.setMaxClipWindow();
    return;
  }
  if (w > 0) x += ajuste === 1 ? div(w - larg, 2) : ajuste === 2 ? w - larg : 0;
  else x -= ajuste === 1 ? div(larg, 2) : ajuste === 2 ? larg : 0;
  t.drawUTF8(x, y, s);
}

function elemento(t, o, e, imagens) {
  const se = typeof o.se === 'string' ? o.se : '';
  const seg = e.hora.seg;
  if ((se === 'tocando' && !e.tocando) || (se === 'pausado' && e.tocando) || (se === 'par' && seg % 2) || (se === 'impar' && !(seg % 2))) return;
  const cor = numero(o, 'cor', 1);
  t.setDrawColor(cor < 0 || cor > 2 ? 1 : cor);
  const x = positivo(numero(o, 'x', 0)), y = positivo(numero(o, 'y', 0));
  const w = positivo(numero(o, 'w', 0)), h = positivo(numero(o, 'h', 0));
  let r = numero(o, 'r', 3);
  r = r < 1 ? 1 : r > 64 ? 64 : r;
  switch (o.e) {
    case 'texto':
      textoEm(t, o, e);
      break;
    case 'letra':
      letraNaCaixa(t, e, x, y, w || 128, h || 36);
      break;
    case 'barra': {
      const cheio = o.de === 'seg' ? div((seg + 1) * w, 60)
        : o.de === 'vol' ? Math.trunc(f32(f32(e.vol) * w))
        : e.dur > 0 ? div(w * (e.pos < e.dur ? e.pos : e.dur), e.dur) : 0;
      if (numero(o, 'borda', 1)) t.drawFrame(x, y, w, h);
      t.drawBox(x, y, cheio, h);
      break;
    }
    case 'disco':
      discoEm(t, x < r ? r : x, y < r ? r : y, r, e.tocando, e.ms);
      break;
    case 'baterias':
      bateriasEm(t, numero(o, 'x', 128), y, e.batTela, e.batCel);
      break;
    case 'marcas':
    case 'ponteiros': {
      if (r < 4) r = 4;
      const cx = x < r ? r : x, cy = y < r ? r : y;
      if (o.e === 'marcas') {
        for (let p = 0; p < 60; p += 5) {
          const de = p % 15 ? r - 3 : r - 6, s = sen60(p), c = sen60(p + 15);
          linhaSkin(t, cx + escala(de, s), cy - escala(de, c), cx + escala(r - 1, s), cy - escala(r - 1, c));
        }
      } else {
        const hr = e.hora;
        ponteiro(t, cx, cy, (hr.hora % 12) * 5 + Math.trunc(hr.min / 12), r >> 1, 3);
        ponteiro(t, cx, cy, hr.min, div(r * 3, 4), 2);
        ponteiro(t, cx, cy, hr.seg, r - 2, 1);
      }
      break;
    }
    case 'linha':
      linhaSkin(t, x, y, positivo(numero(o, 'x2', 0)), positivo(numero(o, 'y2', 0)));
      break;
    case 'caixa':
      if (numero(o, 'cheia', 0)) t.drawBox(x, y, w, h); else t.drawFrame(x, y, w, h);
      break;
    case 'circulo':
      if (numero(o, 'cheio', 0)) t.drawDisc(x < r ? r : x, y < r ? r : y, r); else t.drawCircle(x < r ? r : x, y < r ? r : y, r);
      break;
    case 'imagem': {
      const im = imagens[numero(o, 'i', 0)];
      if (im) t.drawXBM(x, y, im.w, im.h, im.bits);
      break;
    }
  }
  t.setDrawColor(1);
}

// Uma tela do arquivo ("relogio" ou "player"), por cima do que já está na [t].
export function desenhaSkin(t, elementos, e, imagens) {
  for (const o of Array.isArray(elementos) ? elementos : []) if (o && typeof o === 'object') elemento(t, o, e, imagens);
  t.setDrawColor(1);
  t.setMaxClipWindow();
}

// Linha de testes/amostra.json → estado.
export function estadoDe(a) {
  const [ano, mes, dia, hora, min, seg, semana] = a.hora;
  return { ...a, hora: { ano, mes, dia, hora, min, seg, semana } };
}

// Quadro no formato do buffer da ST7920 (1024 bytes, linha a linha, bit 7 à esquerda), em hex.
export function hexDe(t) {
  let h = '';
  for (let i = 0; i < 1024; i++) {
    let b = 0;
    for (let k = 0; k < 8; k++) b = (b << 1) | t.px[i * 8 + k];
    h += b.toString(16).padStart(2, '0');
  }
  return h;
}
