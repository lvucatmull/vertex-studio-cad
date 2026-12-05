// ccall(['string']) allocates the UTF-8 argument on the small WASM stack.
// Project/embedded-image commands must use heap storage, including parse time.
globalThis.studioInvokeCommand = function(module, command) {
  const text = JSON.stringify(command);
  const size = module.lengthBytesUTF8(text) + 1;
  const pointer = module._malloc(size);
  if (!pointer) throw new Error('Not enough memory to read the project');
  try {
    module.stringToUTF8(text, pointer, size);
    return JSON.parse(module.ccall('studio_command', 'string', ['number'], [pointer]));
  } finally {
    module._free(pointer);
  }
};
