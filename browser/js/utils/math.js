// The model stores lengths in centimetres; `unit` ('cm' | 'mm' | 'in') only affects display.
export const CM_PER_INCH = 2.54;
export const MM_PER_CM = 10;
export const cmToUnit = (cm, unit) => {
  if (unit === 'in') return cm / CM_PER_INCH;
  return unit === 'mm' ? cm * MM_PER_CM : cm;
};
export const unitToCm = (val, unit) => {
  if (unit === 'in') return val * CM_PER_INCH;
  return unit === 'mm' ? val / MM_PER_CM : val;
};
export const unitLabel = (unit) => (unit === 'in' || unit === 'mm' ? unit : 'cm');
// A length as the readouts print it: the active unit, two decimals. A value a hair under zero
// (the page width minus a pointer on its right edge) reads "0.00", never "-0.00".
export const unitFixed = (cm, unit) => {
  const text = cmToUnit(cm, unit).toFixed(2);
  return text === '-0.00' ? '0.00' : text;
};

export const clamp = (v, lo, hi) => Math.min(hi, Math.max(lo, v));
