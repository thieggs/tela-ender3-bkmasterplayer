// Confere o editor web (editor/render.js) com a tela: desenha cada exemplo de exemplos/ com
// cada estado de testes/amostra.json e compara com os quadros que o teste_skin.sh gravou com o
// skin.h e o U8g2 de verdade (testes/quadros/), pixel a pixel.
// Rode: node testes/teste_editor.mjs
import { readFileSync, readdirSync } from 'node:fs';
import { Tela, carregaFontes, desenhaSkin, estadoDe, hexDe, imagensDe, textoSkin } from '../editor/render.js';

const raiz = new URL('..', import.meta.url);
const le = (p) => readFileSync(new URL(p, raiz), 'utf8');
let falhas = 0;
const confere = (ok, nome) => {
  if (!ok) falhas++;
  console.log(`${ok ? 'ok ' : 'ERRO'} ${nome}`);
};

const tela = new Tela(carregaFontes(JSON.parse(le('editor/fontes.json'))));
const amostra = JSON.parse(le('testes/amostra.json')).map(estadoDe);
const t = textoSkin('{HH}:{MM}:{SS} {H} {dia} {DIA} {d} de {mes} {dd}/{mm}/{aaaa} {pos} {dur} {rest} {vol} {bat} {cel} {x} {artista} {', amostra[0]);
confere(t === '21:47:36 21 sáb sábado 12 de dez 12/12/2026 1:23 5:55 -4:32 80 80 55 {x} Queen {', 'marcadores: ' + t);

let quadros = 0;
// Na mesma ordem do teste em C++: o U8g2 guarda o recuo da última letra medida entre um e outro.
const arquivos = [...readdirSync(new URL('exemplos/', raiz)).sort().map((a) => 'exemplos/' + a), 'testes/casos.bktela.json'];
for (const caminho of arquivos) {
  const arq = caminho.slice(caminho.lastIndexOf('/') + 1);
  const skin = JSON.parse(le(caminho));
  const imagens = imagensDe(skin);
  confere(skin.bk === 1 && imagens.every(Boolean) && imagens.length === (skin.img || []).length, arq + ': lê');
  const nome = arq.slice(0, arq.indexOf('.'));
  for (const qual of ['relogio', 'player']) {
    if (!Array.isArray(skin[qual])) continue;
    amostra.forEach((e, i) => {
      tela.clear();
      desenhaSkin(tela, skin[qual], e, imagens);
      const q = `${nome}.${qual}.${i}.hex`;
      const esperado = le('testes/quadros/' + q).trim(), feito = hexDe(tela);
      let difs = 0;
      for (let k = 0; k < esperado.length; k++) {
        const x = parseInt(esperado[k], 16) ^ parseInt(feito[k], 16);
        difs += (x & 1) + ((x >> 1) & 1) + ((x >> 2) & 1) + ((x >> 3) & 1);
      }
      confere(difs === 0, q + (difs ? ` (${difs} pixels diferentes)` : ''));
      quadros++;
    });
  }
}
confere(quadros > 0, `${quadros} quadros conferidos`);
console.log(`${falhas} erro(s)`);
process.exit(falhas ? 1 : 0);
