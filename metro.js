const path = require('path');

const shimPath = path.join(__dirname, 'js', 'expo-shim.js');
const shimmedModules = new Set(['expo', 'expo-modules-core']);
const expoGlSource = /[\\/]node_modules[\\/]expo-gl[\\/]/;

function withExpoGlWindows(config) {
  const resolveRequest = config.resolver?.resolveRequest;
  return {
    ...config,
    resolver: {
      ...config.resolver,
      resolveRequest(context, moduleName, platform) {
        if (
          platform === 'windows' &&
          shimmedModules.has(moduleName) &&
          expoGlSource.test(context.originModulePath)
        ) {
          return { type: 'sourceFile', filePath: shimPath };
        }
        return resolveRequest
          ? resolveRequest(context, moduleName, platform)
          : context.resolveRequest(context, moduleName, platform);
      },
    },
  };
}

module.exports = { withExpoGlWindows };
