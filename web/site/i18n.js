// The page follows the first system language it knows. English lives in the
// markup and in the scripts, and each lang-*.js maps that text to another language.
const known = ['en', 'pt', 'es', 'fr', 'de', 'zh'];  // the badge uses the same order
const wanted = navigator.languages.find(tag => known.includes(tag.slice(0, 2).toLowerCase())) || 'en-US';
export let code = wanted.slice(0, 2).toLowerCase();
export let locale = wanted;
export const missing = new Set();
let words;

if (code !== 'en') {
  try {
    words = (await import(`./lang-${code}.js`)).default;
  } catch (error) {
    console.error(error);
    [code, locale] = ['en', 'en-US'];
  }
}
export const language = known.indexOf(code);

export function t(text, values) {
  let result = text;
  if (words) {
    if (Object.hasOwn(words, text)) result = words[text];
    else missing.add(text);
  }
  return values ? result.replace(/\{(\w+)\}/g, (_, name) => values[name]) : result;
}

// Names, keys, numbers and units read the same everywhere.
const same = /^(Tintinha|GitHub|Plic|Ploc|3D|B|P|°C|[^\p{L}\d]*(\d[\d:.,]*[×%mh]?)?)$/u;
function text(value) {
  const plain = value.trim().replace(/\s+/g, ' ');
  if (same.test(plain)) return value;
  const file = plain.match(/^(.+), STL file$/);
  const result = file ? t('{name}, STL file', { name: t(file[1]) }) : t(plain);
  return value.match(/^\s*/)[0] + result + value.match(/\s*$/)[0];
}

if (words) {
  document.documentElement.lang = code === 'pt' ? 'pt-BR' : code === 'zh' ? 'zh-Hans' : code;
  document.title = t(document.title);
  const walker = document.createTreeWalker(document.body, NodeFilter.SHOW_TEXT,
    node => node.parentElement.closest('script, noscript, canvas') ? NodeFilter.FILTER_REJECT : NodeFilter.FILTER_ACCEPT);
  while (walker.nextNode()) {
    const node = walker.currentNode;
    node.data = node.parentElement.dataset.key ? t(node.parentElement.dataset.key) : text(node.data);
  }
  for (const name of ['title', 'aria-label', 'alt', 'data-tag']) {
    for (const element of document.querySelectorAll(`[${name}]`)) element.setAttribute(name, text(element.getAttribute(name)));
  }
  for (const link of document.querySelectorAll('a')) if (Object.hasOwn(words, link.href)) link.href = words[link.href];
}
document.documentElement.classList.remove('translating');
