// Keyboard and mouse state with pointer lock.

export class Input {
  readonly down = new Set<string>();
  private pressedQ = new Set<string>();
  private releasedQ = new Set<string>();
  mouseDX = 0;
  mouseDY = 0;
  wheel = 0;
  buttons = 0;
  private clickQ = new Set<number>();
  locked = false;
  /** pointer lock was refused (sandboxed embed): look by dragging with the right button */
  lockFailed = false;
  enabled = true;

  constructor(private el: HTMLElement) {
    window.addEventListener('keydown', (e) => {
      if (e.code === 'Tab' || e.code === 'Space' || e.code.startsWith('Arrow')) e.preventDefault();
      if (!this.down.has(e.code)) this.pressedQ.add(e.code);
      this.down.add(e.code);
    });
    window.addEventListener('keyup', (e) => {
      this.down.delete(e.code);
      this.releasedQ.add(e.code);
    });
    window.addEventListener('blur', () => { this.down.clear(); this.buttons = 0; });
    el.addEventListener('mousedown', (e) => {
      this.buttons |= 1 << e.button;
      this.clickQ.add(e.button);
    });
    window.addEventListener('mouseup', (e) => { this.buttons &= ~(1 << e.button); });
    window.addEventListener('mousemove', (e) => {
      if (!this.locked && !(this.buttons & 4)) return;
      this.mouseDX += e.movementX;
      this.mouseDY += e.movementY;
    });
    window.addEventListener('wheel', (e) => { this.wheel += Math.sign(e.deltaY); }, { passive: true });
    el.addEventListener('contextmenu', (e) => e.preventDefault());
    document.addEventListener('pointerlockchange', () => {
      this.locked = document.pointerLockElement === el;
    });
    document.addEventListener('pointerlockerror', () => { this.lockFailed = true; });
  }

  lock(): void {
    if (this.locked || this.lockFailed) return;
    if (!this.el.requestPointerLock) { this.lockFailed = true; return; }
    try {
      const p = this.el.requestPointerLock() as unknown as Promise<void> | undefined;
      if (p && typeof p.catch === 'function') p.catch(() => { this.lockFailed = true; });
    } catch { this.lockFailed = true; }
  }

  /** mouse look is live: captured pointer, or right-drag when capture is refused */
  get looking(): boolean { return this.locked || (this.buttons & 4) !== 0; }

  unlock(): void { if (this.locked) document.exitPointerLock(); }

  key(code: string): boolean { return this.enabled && this.down.has(code); }
  pressed(code: string): boolean { return this.enabled && this.pressedQ.has(code); }
  released(code: string): boolean { return this.releasedQ.has(code); }
  clicked(button: number): boolean { return this.enabled && this.clickQ.has(button); }
  button(b: number): boolean { return this.enabled && (this.buttons & (1 << b)) !== 0; }

  /** call once per rendered frame after game logic consumed the edges */
  endFrame(): void {
    this.pressedQ.clear();
    this.releasedQ.clear();
    this.clickQ.clear();
    this.mouseDX = 0;
    this.mouseDY = 0;
    this.wheel = 0;
  }

  /** synthetic input for automated tests */
  inject(code: string, isDown: boolean): void {
    if (isDown) { if (!this.down.has(code)) this.pressedQ.add(code); this.down.add(code); }
    else { this.down.delete(code); this.releasedQ.add(code); }
  }
}
