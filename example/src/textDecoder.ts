class Utf8Decoder {
  decode(input?: ArrayBuffer | ArrayBufferView): string {
    if (!input) {
      return '';
    }
    const bytes = ArrayBuffer.isView(input)
      ? new Uint8Array(input.buffer, input.byteOffset, input.byteLength)
      : new Uint8Array(input);
    let text = '';
    for (let i = 0; i < bytes.length; ) {
      const lead = bytes[i++];
      let codePoint = lead;
      if (lead >= 0xf0) {
        codePoint = ((lead & 0x07) << 18) | ((bytes[i++] & 0x3f) << 12) | ((bytes[i++] & 0x3f) << 6) | (bytes[i++] & 0x3f);
      } else if (lead >= 0xe0) {
        codePoint = ((lead & 0x0f) << 12) | ((bytes[i++] & 0x3f) << 6) | (bytes[i++] & 0x3f);
      } else if (lead >= 0xc0) {
        codePoint = ((lead & 0x1f) << 6) | (bytes[i++] & 0x3f);
      }
      text += String.fromCodePoint(codePoint);
    }
    return text;
  }
}

if (typeof globalThis.TextDecoder === 'undefined') {
  (globalThis as any).TextDecoder = Utf8Decoder;
}
