// Vista previa de enlaces web: título, descripción e imagen, guardados en la tarjeta para
// verlos sin internet. Es lo único de la app que usa la red, y solo al crear la tarjeta
// o al pulsar "Actualizar". (Este archivo es idéntico en las tres versiones.)

import type { Attachment, Idea } from './model';

export interface WebAccess {
  readonly canWeb: boolean;
  /** HTML de la página (limitado de tamaño), o null */
  fetchPage(url: string): Promise<string | null>;
  /** Descarga una imagen a la carpeta de adjuntos */
  downloadAttachment(url: string, name: string): Promise<Attachment | null>;
}

const meta = (doc: Document, ...keys: string[]) => {
  for (const k of keys) {
    const el = doc.querySelector(`meta[property="${k}"], meta[name="${k}"]`);
    const v = el?.getAttribute('content')?.trim();
    if (v) return v;
  }
  return '';
};

export const normalizeUrl = (raw: string) => {
  const s = raw.trim();
  return /^https?:\/\//i.test(s) ? s : 'https://' + s;
};

const hostOf = (url: string) => {
  try {
    return new URL(url).hostname.replace(/^www\./, '');
  } catch {
    return url;
  }
};

/**
 * Datos para una tarjeta de enlace. Si no hay red, devuelve igualmente la tarjeta con
 * la dirección y el nombre del sitio, para rellenar más tarde.
 */
export async function webPreview(access: WebAccess, rawUrl: string): Promise<Partial<Idea>> {
  const url = normalizeUrl(rawUrl);
  const site = hostOf(url);
  const base: Partial<Idea> = { kind: 'web', title: site, body: '', web: { url, site, image: null } };
  if (!access.canWeb) return base;
  let html: string | null = null;
  try {
    html = await access.fetchPage(url);
  } catch {
    html = null;
  }
  if (!html) return base;

  const doc = new DOMParser().parseFromString(html, 'text/html');
  const title = meta(doc, 'og:title', 'twitter:title') || doc.title.trim() || site;
  const description = meta(doc, 'og:description', 'twitter:description', 'description');
  const siteName = meta(doc, 'og:site_name') || site;
  let image: Attachment | null = null;
  const img = meta(doc, 'og:image', 'og:image:url', 'twitter:image', 'twitter:image:src');
  if (img) {
    try {
      const abs = new URL(img, url).toString();
      const ext = /\.(png|jpe?g|gif|webp|avif)(\?|$)/i.exec(abs)?.[1] ?? 'jpg';
      image = await access.downloadAttachment(abs, `vista-previa-${site}.${ext}`);
    } catch {
      image = null;
    }
  }
  return {
    kind: 'web',
    title: title.slice(0, 200),
    body: description.slice(0, 400),
    web: { url, site: siteName.slice(0, 80), image },
  };
}
