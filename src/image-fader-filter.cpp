#include <obs-module.h>

#include <algorithm>
#include <cinttypes>

#define SETTING_MODE "fade_mode"
#define SETTING_LEFT "fade_left"
#define SETTING_RIGHT "fade_right"
#define SETTING_TOP "fade_top"
#define SETTING_BOTTOM "fade_bottom"
#define SETTING_LEFT_POSITION "left_position"
#define SETTING_LEFT_LENGTH "left_length"
#define SETTING_LEFT_OPACITY "left_opacity"
#define SETTING_LEFT_CURVE "left_curve"
#define SETTING_RIGHT_POSITION "right_position"
#define SETTING_RIGHT_LENGTH "right_length"
#define SETTING_RIGHT_OPACITY "right_opacity"
#define SETTING_RIGHT_CURVE "right_curve"
#define SETTING_TOP_POSITION "top_position"
#define SETTING_TOP_LENGTH "top_length"
#define SETTING_TOP_OPACITY "top_opacity"
#define SETTING_TOP_CURVE "top_curve"
#define SETTING_BOTTOM_POSITION "bottom_position"
#define SETTING_BOTTOM_LENGTH "bottom_length"
#define SETTING_BOTTOM_OPACITY "bottom_opacity"
#define SETTING_BOTTOM_CURVE "bottom_curve"
#define SETTING_CENTER_X "radial_center_x"
#define SETTING_CENTER_Y "radial_center_y"
#define SETTING_RADIUS "radial_radius"
#define SETTING_RADIAL_LENGTH "radial_length"
#define SETTING_RADIAL_OPACITY "radial_opacity"
#define SETTING_RADIAL_CURVE "radial_curve"
#define PROPERTY_COPY_LEFT "copy_left_fade_settings"

struct image_fader_filter_data {
	obs_source_t *context = nullptr;
	gs_effect_t *effect = nullptr;

	gs_eparam_t *mode = nullptr;
	gs_eparam_t *fade_enabled = nullptr;
	gs_eparam_t *fade_position = nullptr;
	gs_eparam_t *fade_length = nullptr;
	gs_eparam_t *fade_opacity = nullptr;
	gs_eparam_t *fade_curve = nullptr;
	gs_eparam_t *radial_center = nullptr;
	gs_eparam_t *radial_radius = nullptr;
	gs_eparam_t *radial_length = nullptr;
	gs_eparam_t *radial_opacity = nullptr;
	gs_eparam_t *radial_curve = nullptr;
	gs_eparam_t *source_aspect = nullptr;
	bool params_valid = false;

	int current_mode = 0;
	vec4 enabled{};
	vec4 position{};
	vec4 length{};
	vec4 opacity{};
	vec4 curve{};
	float center_x = 0.5f;
	float center_y = 0.5f;
	float radius = 0.30f;
	float radial_length_value = 0.20f;
	float radial_opacity_value = 1.0f;
	float radial_curve_value = 1.0f;
	float source_aspect_value = 1.0f;

	uint64_t render_count = 0;
	uint64_t skipped_render_count = 0;
};

static inline float clamp_float(double value, float minimum, float maximum)
{
	return static_cast<float>(std::clamp(value, static_cast<double>(minimum),
					     static_cast<double>(maximum)));
}

static void set_vec4(vec4 *value, float x, float y, float z, float w)
{
	value->x = x;
	value->y = y;
	value->z = z;
	value->w = w;
}

static const char *image_fader_filter_name(void *)
{
	return obs_module_text("ImageFaderFilter");
}

static void image_fader_filter_update(void *data, obs_data_t *settings)
{
	auto *filter = static_cast<image_fader_filter_data *>(data);

	filter->current_mode = std::clamp(static_cast<int>(obs_data_get_int(settings, SETTING_MODE)), 0, 1);

	set_vec4(&filter->enabled,
		 obs_data_get_bool(settings, SETTING_LEFT) ? 1.0f : 0.0f,
		 obs_data_get_bool(settings, SETTING_RIGHT) ? 1.0f : 0.0f,
		 obs_data_get_bool(settings, SETTING_TOP) ? 1.0f : 0.0f,
		 obs_data_get_bool(settings, SETTING_BOTTOM) ? 1.0f : 0.0f);

	set_vec4(&filter->position,
		 clamp_float(obs_data_get_double(settings, SETTING_LEFT_POSITION), 0.0f, 0.99f),
		 clamp_float(obs_data_get_double(settings, SETTING_RIGHT_POSITION), 0.0f, 0.99f),
		 clamp_float(obs_data_get_double(settings, SETTING_TOP_POSITION), 0.0f, 0.99f),
		 clamp_float(obs_data_get_double(settings, SETTING_BOTTOM_POSITION), 0.0f, 0.99f));
	set_vec4(&filter->length,
		 clamp_float(obs_data_get_double(settings, SETTING_LEFT_LENGTH), 0.01f, 1.0f),
		 clamp_float(obs_data_get_double(settings, SETTING_RIGHT_LENGTH), 0.01f, 1.0f),
		 clamp_float(obs_data_get_double(settings, SETTING_TOP_LENGTH), 0.01f, 1.0f),
		 clamp_float(obs_data_get_double(settings, SETTING_BOTTOM_LENGTH), 0.01f, 1.0f));
	set_vec4(&filter->opacity,
		 clamp_float(obs_data_get_double(settings, SETTING_LEFT_OPACITY), 0.0f, 1.0f),
		 clamp_float(obs_data_get_double(settings, SETTING_RIGHT_OPACITY), 0.0f, 1.0f),
		 clamp_float(obs_data_get_double(settings, SETTING_TOP_OPACITY), 0.0f, 1.0f),
		 clamp_float(obs_data_get_double(settings, SETTING_BOTTOM_OPACITY), 0.0f, 1.0f));
	set_vec4(&filter->curve,
		 clamp_float(obs_data_get_double(settings, SETTING_LEFT_CURVE), 0.1f, 4.0f),
		 clamp_float(obs_data_get_double(settings, SETTING_RIGHT_CURVE), 0.1f, 4.0f),
		 clamp_float(obs_data_get_double(settings, SETTING_TOP_CURVE), 0.1f, 4.0f),
		 clamp_float(obs_data_get_double(settings, SETTING_BOTTOM_CURVE), 0.1f, 4.0f));

	filter->center_x = clamp_float(obs_data_get_double(settings, SETTING_CENTER_X), 0.0f, 1.0f);
	filter->center_y = clamp_float(obs_data_get_double(settings, SETTING_CENTER_Y), 0.0f, 1.0f);
	filter->radius = clamp_float(obs_data_get_double(settings, SETTING_RADIUS), 0.0f, 1.0f);
	filter->radial_length_value = clamp_float(obs_data_get_double(settings, SETTING_RADIAL_LENGTH), 0.01f, 1.0f);
	filter->radial_opacity_value = clamp_float(obs_data_get_double(settings, SETTING_RADIAL_OPACITY), 0.0f, 1.0f);
	filter->radial_curve_value = clamp_float(obs_data_get_double(settings, SETTING_RADIAL_CURVE), 0.1f, 4.0f);
}

static void *image_fader_filter_create(obs_data_t *settings, obs_source_t *source)
{
	auto *filter = new image_fader_filter_data();
	filter->context = source;

	char *effect_path = obs_module_file("effects/image-fader.effect");
	char *error_string = nullptr;

	obs_enter_graphics();
	filter->effect = gs_effect_create_from_file(effect_path, &error_string);
	obs_leave_graphics();
	bfree(effect_path);

	if (!filter->effect) {
		blog(LOG_ERROR, "[ImageFader] Could not load image-fader.effect: %s",
		     error_string ? error_string : "unknown error");
		bfree(error_string);
		delete filter;
		return nullptr;
	}
	bfree(error_string);

	filter->mode = gs_effect_get_param_by_name(filter->effect, "fade_mode");
	filter->fade_enabled = gs_effect_get_param_by_name(filter->effect, "fade_enabled");
	filter->fade_position = gs_effect_get_param_by_name(filter->effect, "fade_position");
	filter->fade_length = gs_effect_get_param_by_name(filter->effect, "fade_length");
	filter->fade_opacity = gs_effect_get_param_by_name(filter->effect, "fade_opacity");
	filter->fade_curve = gs_effect_get_param_by_name(filter->effect, "fade_curve");
	filter->radial_center = gs_effect_get_param_by_name(filter->effect, "radial_center");
	filter->radial_radius = gs_effect_get_param_by_name(filter->effect, "radial_radius");
	filter->radial_length = gs_effect_get_param_by_name(filter->effect, "radial_length");
	filter->radial_opacity = gs_effect_get_param_by_name(filter->effect, "radial_opacity");
	filter->radial_curve = gs_effect_get_param_by_name(filter->effect, "radial_curve");
	filter->source_aspect = gs_effect_get_param_by_name(filter->effect, "source_aspect");

	filter->params_valid = filter->mode && filter->fade_enabled && filter->fade_position &&
		filter->fade_length && filter->fade_opacity && filter->fade_curve &&
		filter->radial_center && filter->radial_radius && filter->radial_length &&
		filter->radial_opacity && filter->radial_curve && filter->source_aspect;

	if (!filter->params_valid) {
		blog(LOG_ERROR, "[ImageFader] One or more effect parameters are missing");
		obs_enter_graphics();
		gs_effect_destroy(filter->effect);
		obs_leave_graphics();
		delete filter;
		return nullptr;
	}

	image_fader_filter_update(filter, settings);
	return filter;
}

static void image_fader_filter_destroy(void *data)
{
	auto *filter = static_cast<image_fader_filter_data *>(data);
	if (!filter)
		return;

	blog(LOG_INFO, "[ImageFader] Destroying filter: source='%s', rendered_frames=%" PRIu64
	     ", skipped_frames=%" PRIu64,
	     filter->context ? obs_source_get_name(filter->context) : "(null)",
	     filter->render_count, filter->skipped_render_count);

	obs_enter_graphics();
	if (filter->effect)
		gs_effect_destroy(filter->effect);
	obs_leave_graphics();
	delete filter;
}

static void image_fader_filter_render(void *data, gs_effect_t *)
{
	auto *filter = static_cast<image_fader_filter_data *>(data);
	++filter->render_count;

	if (!filter->effect || !filter->params_valid) {
		++filter->skipped_render_count;
		obs_source_skip_video_filter(filter->context);
		return;
	}

	obs_source_t *target = obs_filter_get_target(filter->context);
	if (!target) {
		++filter->skipped_render_count;
		obs_source_skip_video_filter(filter->context);
		return;
	}

	const uint32_t width = obs_source_get_width(target);
	const uint32_t height = obs_source_get_height(target);
	if (!width || !height) {
		++filter->skipped_render_count;
		obs_source_skip_video_filter(filter->context);
		return;
	}

	if (!obs_source_process_filter_begin(filter->context, GS_RGBA, OBS_NO_DIRECT_RENDERING)) {
		++filter->skipped_render_count;
		return;
	}

	filter->source_aspect_value = static_cast<float>(width) / static_cast<float>(height);
	gs_effect_set_int(filter->mode, filter->current_mode);
	gs_effect_set_vec4(filter->fade_enabled, &filter->enabled);
	gs_effect_set_vec4(filter->fade_position, &filter->position);
	gs_effect_set_vec4(filter->fade_length, &filter->length);
	gs_effect_set_vec4(filter->fade_opacity, &filter->opacity);
	gs_effect_set_vec4(filter->fade_curve, &filter->curve);

	vec2 center;
	center.x = filter->center_x;
	center.y = filter->center_y;
	gs_effect_set_vec2(filter->radial_center, &center);
	gs_effect_set_float(filter->radial_radius, filter->radius);
	gs_effect_set_float(filter->radial_length, filter->radial_length_value);
	gs_effect_set_float(filter->radial_opacity, filter->radial_opacity_value);
	gs_effect_set_float(filter->radial_curve, filter->radial_curve_value);
	gs_effect_set_float(filter->source_aspect, filter->source_aspect_value);

	obs_source_process_filter_end(filter->context, filter->effect, width, height);
}

static void image_fader_set_mode_visibility(obs_properties_t *properties, int selected_mode)
{
	const bool linear = selected_mode == 0;
	const char *linear_properties[] = {
		SETTING_LEFT, SETTING_LEFT_POSITION, SETTING_LEFT_LENGTH, SETTING_LEFT_OPACITY, SETTING_LEFT_CURVE,
		PROPERTY_COPY_LEFT,
		SETTING_RIGHT, SETTING_RIGHT_POSITION, SETTING_RIGHT_LENGTH, SETTING_RIGHT_OPACITY, SETTING_RIGHT_CURVE,
		SETTING_TOP, SETTING_TOP_POSITION, SETTING_TOP_LENGTH, SETTING_TOP_OPACITY, SETTING_TOP_CURVE,
		SETTING_BOTTOM, SETTING_BOTTOM_POSITION, SETTING_BOTTOM_LENGTH, SETTING_BOTTOM_OPACITY, SETTING_BOTTOM_CURVE,
	};
	const char *radial_properties[] = {
		SETTING_CENTER_X, SETTING_CENTER_Y, SETTING_RADIUS,
		SETTING_RADIAL_LENGTH, SETTING_RADIAL_OPACITY, SETTING_RADIAL_CURVE,
	};

	for (const char *name : linear_properties) {
		if (obs_property_t *property = obs_properties_get(properties, name))
			obs_property_set_visible(property, linear);
	}
	for (const char *name : radial_properties) {
		if (obs_property_t *property = obs_properties_get(properties, name))
			obs_property_set_visible(property, !linear);
	}
}

static bool image_fader_mode_changed(obs_properties_t *properties, obs_property_t *, obs_data_t *settings)
{
	image_fader_set_mode_visibility(properties,
		static_cast<int>(obs_data_get_int(settings, SETTING_MODE)));
	return true;
}

static bool image_fader_copy_left_fade_settings(obs_properties_t *, obs_property_t *, void *data)
{
	auto *filter = static_cast<image_fader_filter_data *>(data);
	if (!filter || !filter->context)
		return false;

	obs_data_t *settings = obs_source_get_settings(filter->context);
	if (!settings)
		return false;

	const bool enabled = obs_data_get_bool(settings, SETTING_LEFT);
	const double position = obs_data_get_double(settings, SETTING_LEFT_POSITION);
	const double length = obs_data_get_double(settings, SETTING_LEFT_LENGTH);
	const double opacity = obs_data_get_double(settings, SETTING_LEFT_OPACITY);
	const double curve = obs_data_get_double(settings, SETTING_LEFT_CURVE);

	const char *enabled_keys[] = {SETTING_RIGHT, SETTING_TOP, SETTING_BOTTOM};
	const char *position_keys[] = {SETTING_RIGHT_POSITION, SETTING_TOP_POSITION, SETTING_BOTTOM_POSITION};
	const char *length_keys[] = {SETTING_RIGHT_LENGTH, SETTING_TOP_LENGTH, SETTING_BOTTOM_LENGTH};
	const char *opacity_keys[] = {SETTING_RIGHT_OPACITY, SETTING_TOP_OPACITY, SETTING_BOTTOM_OPACITY};
	const char *curve_keys[] = {SETTING_RIGHT_CURVE, SETTING_TOP_CURVE, SETTING_BOTTOM_CURVE};

	for (size_t i = 0; i < 3; ++i) {
		obs_data_set_bool(settings, enabled_keys[i], enabled);
		obs_data_set_double(settings, position_keys[i], position);
		obs_data_set_double(settings, length_keys[i], length);
		obs_data_set_double(settings, opacity_keys[i], opacity);
		obs_data_set_double(settings, curve_keys[i], curve);
	}

	obs_source_update(filter->context, settings);
	obs_data_release(settings);
	return true;
}

static obs_properties_t *image_fader_filter_properties(void *data)
{
	obs_properties_t *properties = obs_properties_create();
	if (!properties)
		return nullptr;

	obs_property_t *mode = obs_properties_add_list(properties, SETTING_MODE,
		obs_module_text("FadeMode"), OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_INT);
	obs_property_list_add_int(mode, obs_module_text("LinearFade"), 0);
	obs_property_list_add_int(mode, obs_module_text("RadialFade"), 1);
	obs_property_set_modified_callback(mode, image_fader_mode_changed);

	obs_properties_add_bool(properties, SETTING_LEFT, obs_module_text("FadeLeft"));
	obs_properties_add_float_slider(properties, SETTING_LEFT_POSITION, obs_module_text("LeftPosition"), 0.0, 0.99, 0.001);
	obs_properties_add_float_slider(properties, SETTING_LEFT_LENGTH, obs_module_text("LeftLength"), 0.01, 1.0, 0.001);
	obs_properties_add_float_slider(properties, SETTING_LEFT_OPACITY, obs_module_text("LeftOpacity"), 0.0, 1.0, 0.01);
	obs_properties_add_float_slider(properties, SETTING_LEFT_CURVE, obs_module_text("LeftCurve"), 0.1, 4.0, 0.05);
	obs_properties_add_button2(properties, PROPERTY_COPY_LEFT,
		obs_module_text("CopyLeftFadeSettings"), image_fader_copy_left_fade_settings, data);

	obs_properties_add_bool(properties, SETTING_RIGHT, obs_module_text("FadeRight"));
	obs_properties_add_float_slider(properties, SETTING_RIGHT_POSITION, obs_module_text("RightPosition"), 0.0, 0.99, 0.001);
	obs_properties_add_float_slider(properties, SETTING_RIGHT_LENGTH, obs_module_text("RightLength"), 0.01, 1.0, 0.001);
	obs_properties_add_float_slider(properties, SETTING_RIGHT_OPACITY, obs_module_text("RightOpacity"), 0.0, 1.0, 0.01);
	obs_properties_add_float_slider(properties, SETTING_RIGHT_CURVE, obs_module_text("RightCurve"), 0.1, 4.0, 0.05);

	obs_properties_add_bool(properties, SETTING_TOP, obs_module_text("FadeTop"));
	obs_properties_add_float_slider(properties, SETTING_TOP_POSITION, obs_module_text("TopPosition"), 0.0, 0.99, 0.001);
	obs_properties_add_float_slider(properties, SETTING_TOP_LENGTH, obs_module_text("TopLength"), 0.01, 1.0, 0.001);
	obs_properties_add_float_slider(properties, SETTING_TOP_OPACITY, obs_module_text("TopOpacity"), 0.0, 1.0, 0.01);
	obs_properties_add_float_slider(properties, SETTING_TOP_CURVE, obs_module_text("TopCurve"), 0.1, 4.0, 0.05);

	obs_properties_add_bool(properties, SETTING_BOTTOM, obs_module_text("FadeBottom"));
	obs_properties_add_float_slider(properties, SETTING_BOTTOM_POSITION, obs_module_text("BottomPosition"), 0.0, 0.99, 0.001);
	obs_properties_add_float_slider(properties, SETTING_BOTTOM_LENGTH, obs_module_text("BottomLength"), 0.01, 1.0, 0.001);
	obs_properties_add_float_slider(properties, SETTING_BOTTOM_OPACITY, obs_module_text("BottomOpacity"), 0.0, 1.0, 0.01);
	obs_properties_add_float_slider(properties, SETTING_BOTTOM_CURVE, obs_module_text("BottomCurve"), 0.1, 4.0, 0.05);

	obs_properties_add_float_slider(properties, SETTING_CENTER_X, obs_module_text("RadialCenterX"), 0.0, 1.0, 0.001);
	obs_properties_add_float_slider(properties, SETTING_CENTER_Y, obs_module_text("RadialCenterY"), 0.0, 1.0, 0.001);
	obs_properties_add_float_slider(properties, SETTING_RADIUS, obs_module_text("RadialRadius"), 0.0, 1.0, 0.001);
	obs_properties_add_float_slider(properties, SETTING_RADIAL_LENGTH, obs_module_text("RadialLength"), 0.01, 1.0, 0.001);
	obs_properties_add_float_slider(properties, SETTING_RADIAL_OPACITY, obs_module_text("RadialOpacity"), 0.0, 1.0, 0.01);
	obs_properties_add_float_slider(properties, SETTING_RADIAL_CURVE, obs_module_text("RadialCurve"), 0.1, 4.0, 0.05);

	int selected_mode = 0;
	auto *filter = static_cast<image_fader_filter_data *>(data);
	if (filter && filter->context) {
		obs_data_t *settings = obs_source_get_settings(filter->context);
		if (settings) {
			selected_mode = static_cast<int>(obs_data_get_int(settings, SETTING_MODE));
			obs_data_release(settings);
		}
	}
	image_fader_set_mode_visibility(properties, selected_mode);
	return properties;
}

static void image_fader_filter_defaults(obs_data_t *settings)
{
	obs_data_set_default_int(settings, SETTING_MODE, 0);
	obs_data_set_default_bool(settings, SETTING_LEFT, false);
	obs_data_set_default_bool(settings, SETTING_RIGHT, false);
	obs_data_set_default_bool(settings, SETTING_TOP, false);
	obs_data_set_default_bool(settings, SETTING_BOTTOM, false);

	const char *side_settings[][4] = {
		{SETTING_LEFT_POSITION, SETTING_LEFT_LENGTH, SETTING_LEFT_OPACITY, SETTING_LEFT_CURVE},
		{SETTING_RIGHT_POSITION, SETTING_RIGHT_LENGTH, SETTING_RIGHT_OPACITY, SETTING_RIGHT_CURVE},
		{SETTING_TOP_POSITION, SETTING_TOP_LENGTH, SETTING_TOP_OPACITY, SETTING_TOP_CURVE},
		{SETTING_BOTTOM_POSITION, SETTING_BOTTOM_LENGTH, SETTING_BOTTOM_OPACITY, SETTING_BOTTOM_CURVE},
	};
	for (const auto &side : side_settings) {
		obs_data_set_default_double(settings, side[0], 0.0);
		obs_data_set_default_double(settings, side[1], 0.25);
		obs_data_set_default_double(settings, side[2], 1.0);
		obs_data_set_default_double(settings, side[3], 1.0);
	}

	obs_data_set_default_double(settings, SETTING_CENTER_X, 0.5);
	obs_data_set_default_double(settings, SETTING_CENTER_Y, 0.5);
	obs_data_set_default_double(settings, SETTING_RADIUS, 0.30);
	obs_data_set_default_double(settings, SETTING_RADIAL_LENGTH, 0.20);
	obs_data_set_default_double(settings, SETTING_RADIAL_OPACITY, 1.0);
	obs_data_set_default_double(settings, SETTING_RADIAL_CURVE, 1.0);
}

struct obs_source_info image_fader_filter_info = [] {
	obs_source_info info{};
	info.id = "image_fader";
	info.type = OBS_SOURCE_TYPE_FILTER;
	info.output_flags = OBS_SOURCE_VIDEO;
	info.get_name = image_fader_filter_name;
	info.create = image_fader_filter_create;
	info.destroy = image_fader_filter_destroy;
	info.update = image_fader_filter_update;
	info.get_defaults = image_fader_filter_defaults;
	info.get_properties = image_fader_filter_properties;
	info.video_render = image_fader_filter_render;
	return info;
}();
