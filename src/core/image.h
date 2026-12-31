#ifndef CORE_IMAGE_H
#define CORE_IMAGE_H

#include "core/encoding.h"
#include "core/image_group.h"
#include "graphics/color.h"

#define IMAGE_MAIN_ENTRIES 10000
#define IMAGE_MAX_GROUPS 300

#define IMAGE_FONT_MULTIBYTE_OFFSET 10000
#define IMAGE_FONT_MULTIBYTE_TRAD_CHINESE_MAX_CHARS 2585
#define IMAGE_FONT_MULTIBYTE_SIMP_CHINESE_MAX_CHARS 2250
#define IMAGE_FONT_MULTIBYTE_KOREAN_MAX_CHARS 2350
#define IMAGE_FONT_MULTIBYTE_JAPANESE_MAX_CHARS 3321

#define IMAGE_FONT_CUSTOM_OFFSET 14000 //new letters and symbols added via assets
#define IMAGE_FONT_CUSTOM_MAX_CHARS 1000 // unless another group like symbols is added, this can be expanded

#define IMAGE_ATLAS_BIT_OFFSET 28
#define IMAGE_ATLAS_BIT_MASK 0x0fffffff

// Image-id flag indicating the id refers to the auxiliary main file (c3.555
// loaded in editor mode). Set on values returned by image_group_aux();
// image_get() detects this flag and routes through aux storage.
#define IMAGE_AUX_FLAG 0x40000000

#define FOOTPRINT_WIDTH 58
#define FOOTPRINT_HEIGHT 30
#define FOOTPRINT_HALF_HEIGHT 15

/**
 * @file
 * Image functions
 */

 /**
  * Image animation metadata
  */
typedef struct {
    int num_sprites;
    int sprite_offset_x;
    int sprite_offset_y;
    int can_reverse;
    int speed_id;
    int start_offset;
} image_animation;

/**
 * Image metadata
 */
typedef struct image {
    int x_offset;
    int y_offset;
    int width;
    int height;
    struct {
        int width;
        int height;
    } original;
    int is_isometric;
    struct image *top;
    image_animation *animation;
    struct {
        int id;
        int x_offset;
        int y_offset;
    } atlas;
} image;

/**
 * Image copy information
 */
typedef struct {
    struct {
        int x;
        int y;
        int width;
        int height;
        const color_t *pixels;
    } src;
    struct {
        int x;
        int y;
        int width;
        int height;
        color_t *pixels;
    } dst;
    struct {
        int x_offset;
        int y_offset;
        int width;
        int height;
    } rect;
} image_copy_info;

/**
 * Loads the image collection for the specified climate
 * @param climate_id Climate to load
 * @param is_editor Whether to load the editor graphics or not
 * @param force_reload Whether to force loading graphics even if climate/editor are the same
 * @param keep_atlas_buffers Whether to keep the atlas buffers in memory after the images are created
 * @return boolean true on success, false on failure
 */
int image_load_climate(int climate_id, int is_editor, int force_reload, int keep_atlas_buffers);

/**
 * Indicates whether the currently loaded main graphics use the Brazilian Portuguese font layout.
 * @return 1 for the Brazilian Portuguese layout, 0 otherwise
 */
int image_uses_brazilian_portuguese_font_layout(void);

/**
 * Loads external fonts file (Cyrillic and Traditional Chinese)
 * @return boolean true on success, false on failure
 */
int image_load_fonts(encoding_type encoding);

/**
 * Loads the image collection for the specified enemy
 * @param enemy_id Enemy to load
 * @return boolean true on success, false on failure
 */
int image_load_enemy(int enemy_id);

/**
 * Indicates whether an image is external or not
 * @param img Image to check
 * @return 1 if image is external, 0 otherwise
 */
int image_is_external(const image *img);

/**
 * Loads the pixel data of an external image
 * @param dst The pixel buffer where the image data will be stored
 * @param img Image to load
 * @param row_width The width of the pixel buffer, in pixels
 * @return 1 if successful, 0 otherwise
 */
int image_load_external_pixels(color_t *dst, const image *img, int row_width);

/**
 * Loads the external data of an image
 * @param img Image to load
 * @param is_aux Whether to load from aux_data
 * @return The image to pass to the renderer. Always draw this one, not img: for large images
 *         it is a copy that points to a separate texture slot. The copy is only valid until
 *         the next call for a large image, so draw it right away and do not store it
 */
const image *image_load_external_data(const image *img, int is_aux);

/**
 * Gets the real width and height of an external image
 * @param img Image to check
 * @param width The variable to set the width
 * @param height The variable to set the height
 * @return 1 if the dimensions could be set, 0 otherwise
 */
int image_get_external_dimensions(const image *img, int *width, int *height);

/**
 * Crops the transparent pixels around an image
 * @param img The image to crop
 * @param pixels The pixel data of the image
 */
void image_crop(image *img, const color_t *pixels);

/**
 * Gets the image id of the first image in the group
 * @param group Image group
 * @return Image id of first image
 */
int image_group(int group);

/**
 * Gets an image by id
 * @param id Image ID
 * @return Image
 */
const image *image_get(int id);

/**
 * Gets a letter image by offset within font group
 * @param letter_id Letter offset
 * @return Image
 */
const image *image_letter(int letter_id);

/**
 * Gets an enemy image by id
 * @param id Enemy image ID
 * @return Enemy image
 */
const image *image_get_enemy(int id);

/**
 * Gets the image id of the first image in a group of the auxiliary main file
 * (c3.555 loaded alongside c3map.555 in editor mode). Returns 0 if aux is not loaded.
 * @param group Image group
 * @return Image id of first image in aux, or 0
 */
int image_group_aux(int group);

/**
 * Gets an image from the auxiliary main file by id (c3.555 in editor mode).
 * Returns a dummy image if aux is not loaded.
 * @param id Image ID within the aux file
 * @return Image
 */
const image *image_get_aux(int id);

/**
 * @return non-zero if the auxiliary main file is loaded
 */
int image_aux_is_loaded(void);

/**
 * Returns the per-atlas pixel buffer pointers for the aux atlas while it is
 * prepared but not yet uploaded (between image_load_main_aux_prepare and
 * finalize). Used by the asset/layer system to compose pixels from c3.555
 * in editor mode. Returns NULL after finalize.
 */
color_t **image_aux_atlas_buffers(void);

/**
 * Returns the per-atlas pixel widths (in pixels) matching image_aux_atlas_buffers.
 * Returns NULL after finalize.
 */
int *image_aux_atlas_widths(void);

/**
 * Get the dimensions of an external image stored in the aux file (c3.555 in
 * editor mode). Returns 1 on success, 0 if not aux/external or out of range.
 */
int image_get_external_dimensions_aux(const image *img, int *width, int *height);

/**
 * Load pixel data of an external image stored in the aux file (c3.555).
 * Returns 1 on success.
 */
int image_load_external_pixels_aux(color_t *dst, const image *img, int row_width);

/**
 * Copies an image
 * @param copy The copy information
 */
void image_copy(const image_copy_info *copy);

/**
 * Copies an isometric footprint
 * @param copy The copy information
 */
void image_copy_isometric_footprint(const image_copy_info *copy);

#endif // CORE_IMAGE_H
