// Copiar / cortar / pegar tarjetas con Ctrl+C / Ctrl+X / Ctrl+V. Sin framework.
// (Este archivo es idéntico en las tres versiones.)
//
// Los navegadores de las apps (sobre todo WebKitGTK en Linux) solo copian y pegan
// dentro de campos de texto. Por eso, al pulsar el atajo fuera de un campo, se pasa el
// foco un instante a un área de texto invisible: el sistema copia de ella o pega en ella,
// y aquí se recoge el resultado.

export interface ClipboardHandlers {
  /** Texto a copiar (las tarjetas seleccionadas), o null si no hay nada */
  copy(): string | null;
  /** Como copy(), y además borra lo seleccionado */
  cut(): string | null;
  /** Lo pegado: texto, archivos o imágenes */
  paste(data: DataTransfer): void;
}

const isEditable = (el: EventTarget | null) =>
  el instanceof HTMLElement && !!el.closest('input, textarea, select, [contenteditable="true"]');

export function installClipboard(h: ClipboardHandlers): () => void {
  const catcher = document.createElement('textarea');
  catcher.setAttribute('aria-hidden', 'true');
  catcher.tabIndex = -1;
  catcher.style.cssText = 'position:fixed;left:-9999px;top:0;width:10px;height:10px;opacity:0;';
  document.body.append(catcher);

  let restore: HTMLElement | null = null;
  const done = () => {
    catcher.value = '';
    catcher.blur();
    restore?.focus?.({ preventScroll: true });
    restore = null;
  };

  const onKey = (e: KeyboardEvent) => {
    if (!(e.ctrlKey || e.metaKey) || e.altKey || e.shiftKey) return;
    const k = e.key.toLowerCase();
    if (k !== 'c' && k !== 'x' && k !== 'v') return;
    if (e.target !== catcher && isEditable(e.target)) return; // dentro de un campo: lo normal
    if (k !== 'v' && window.getSelection()?.toString()) return; // hay texto seleccionado
    restore = document.activeElement instanceof HTMLElement && document.activeElement !== document.body ? document.activeElement : null;
    if (k === 'v') {
      catcher.value = '';
      catcher.focus({ preventScroll: true });
      return; // el evento "paste" llegará al área invisible
    }
    const text = k === 'c' ? h.copy() : h.cut();
    if (!text) return;
    catcher.value = text;
    catcher.focus({ preventScroll: true });
    catcher.select();
    setTimeout(done, 0); // primero se copia y luego se devuelve el foco
  };

  const onPaste = (e: ClipboardEvent) => {
    e.preventDefault();
    if (e.clipboardData) h.paste(e.clipboardData);
    setTimeout(done, 0);
  };

  window.addEventListener('keydown', onKey, true);
  catcher.addEventListener('paste', onPaste);
  return () => {
    window.removeEventListener('keydown', onKey, true);
    catcher.remove();
  };
}

/** Archivos de lo pegado (p. ej. una captura de pantalla) */
export function pastedFiles(data: DataTransfer): File[] {
  const files = Array.from(data.files ?? []);
  if (files.length) return files;
  const out: File[] = [];
  for (const item of Array.from(data.items ?? [])) {
    if (item.kind !== 'file') continue;
    const f = item.getAsFile();
    if (f) out.push(f);
  }
  return out;
}
