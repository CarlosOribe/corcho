// Ayudantes mínimos para construir la interfaz HTML.

export const $ = <T extends HTMLElement>(sel: string) => document.querySelector<T>(sel)!;

/** Crea un elemento con clase, texto y atributos (el texto nunca se interpreta como HTML) */
export function el<K extends keyof HTMLElementTagNameMap>(
  tag: K,
  props: Partial<HTMLElementTagNameMap[K]> & { className?: string } = {},
  ...children: (Node | string)[]
): HTMLElementTagNameMap[K] {
  const e = Object.assign(document.createElement(tag), props);
  e.append(...children);
  return e;
}

/** Centro de la ventana (donde aparecen las tarjetas nuevas) */
export const center = () => ({ x: innerWidth / 2, y: innerHeight / 2 });
