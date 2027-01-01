// SPDX-License-Identifier: MIT
#pragma once
struct d4l_image;
int d4l_image_export(struct d4l_image **image, unsigned width, unsigned height, int bgra);
void d4l_image_destroy(struct d4l_image *image);
void d4l_upload(struct d4l_image *image);
void d4l_present_fini(void);
