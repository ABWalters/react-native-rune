// A window's scale changes after it opens and as it moves between screens. <Image> picks its file
// as it renders, so each one renders again when the scale does. js/metro.config.js swaps this in.
import { useSyncExternalStore } from 'react';
import { Dimensions, PixelRatio } from 'react-native';
import Image from 'react-native/Libraries/Image/Image.ios';

function subscribe(changed) {
  const subscription = Dimensions.addEventListener('change', changed);
  return () => subscription.remove();
}

function ScaledImage(props) {
  useSyncExternalStore(subscribe, () => PixelRatio.get());
  return <Image {...props} />;
}

// getSize, prefetch, resolveAssetSource and the rest.
export default Object.assign(ScaledImage, Image);
