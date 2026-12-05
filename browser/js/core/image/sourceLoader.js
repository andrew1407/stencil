// The bytes half of the Open-Image dialog: a video file becomes its captured still frame.
import { isVideoFile, videoFileToImageFile } from '../export/videoFrame.js';

export const toFrameIfVideo = async (file, frameIndex = 0) => {
  if (!isVideoFile(file)) return file;
  return await videoFileToImageFile(file, frameIndex);
};
