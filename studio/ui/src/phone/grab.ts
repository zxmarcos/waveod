// Taking hold of a knob or slider takes intent, so that scrolling past one does not turn it: hold the finger still
// for a moment, or drag sideways. An up or down swipe without the hold scrolls the page.

const HOLD_MS = 220;
const SLOP = 8;                                       // a finger held "still" may move this much

export interface Drag {
  start(): void;
  /** the finger's travel since it took hold, right and up positive */
  move(right: number, up: number, node: HTMLElement): void;
}

/** `{@attach grab(() => drag)}` */
export const grab = (current: () => Drag) => (node: HTMLElement) => {
  let at: { id: number; x: number; y: number } | null = null;
  let held = false;
  let timer = 0;

  const take = (x: number, y: number) => {
    if (!at) return;
    clearTimeout(timer);
    held = true;
    at.x = x;
    at.y = y;
    node.setPointerCapture(at.id);
    node.classList.add('held');
    current().start();
  };
  const drop = () => {
    clearTimeout(timer);
    at = null;
    held = false;
    node.classList.remove('held');
  };
  const down = (e: PointerEvent) => {
    if ((e.target as Element).closest('button')) return;
    drop();
    at = { id: e.pointerId, x: e.clientX, y: e.clientY };
    const { clientX, clientY } = e;
    timer = window.setTimeout(() => take(clientX, clientY), HOLD_MS);
  };
  const move = (e: PointerEvent) => {
    if (!at || e.pointerId !== at.id) return;
    const dx = e.clientX - at.x, dy = e.clientY - at.y;
    if (held) current().move(dx, -dy, node);
    else if (Math.abs(dx) > SLOP * 1.5 && Math.abs(dx) > Math.abs(dy) * 1.5) take(e.clientX, e.clientY);
    else if (Math.abs(dy) > SLOP) drop();             // a swipe: leave it to the scrolling
  };
  // once held, the page must not scroll under the finger
  const touch = (e: TouchEvent) => { if (held) e.preventDefault(); };

  node.addEventListener('pointerdown', down);
  node.addEventListener('pointermove', move);
  node.addEventListener('pointerup', drop);
  node.addEventListener('pointercancel', drop);
  node.addEventListener('touchmove', touch, { passive: false });
  return () => {
    drop();
    node.removeEventListener('pointerdown', down);
    node.removeEventListener('pointermove', move);
    node.removeEventListener('pointerup', drop);
    node.removeEventListener('pointercancel', drop);
    node.removeEventListener('touchmove', touch);
  };
};
