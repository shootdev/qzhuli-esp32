#ifndef LCD_DISPLAY_H
#define LCD_DISPLAY_H

#include "gif/lvgl_gif.h"
#include "lvgl_display.h"

#include <esp_lcd_panel_io.h>
#include <esp_lcd_panel_ops.h>
#include <atomic>
#include <memory>
#include <string>
#include <thread>

#define PREVIEW_IMAGE_DURATION_MS 5000

class LcdDisplay : public LvglDisplay {
protected:
    esp_lcd_panel_io_handle_t panel_io_ = nullptr;
    esp_lcd_panel_handle_t panel_ = nullptr;

    lv_draw_buf_t draw_buf_;
    lv_obj_t* top_bar_ = nullptr;
    lv_obj_t* status_bar_ = nullptr;
    lv_obj_t* content_ = nullptr;
    lv_obj_t* container_ = nullptr;
    lv_obj_t* side_bar_ = nullptr;
    lv_obj_t* bottom_bar_ = nullptr;
    lv_obj_t* preview_image_ = nullptr;
    lv_obj_t* emoji_label_ = nullptr;
    lv_obj_t* emoji_image_ = nullptr;
    std::unique_ptr<LvglGif> gif_controller_ = nullptr;
    bool emotion_uses_image_ = false;
    lv_obj_t* emoji_box_ = nullptr;
    lv_obj_t* chat_message_label_ = nullptr;
    lv_obj_t* caption_spans_ = nullptr;   // 逐字高亮用 span 组（多色文本）
    int caption_offset_ = 0;               // 正文滚动偏移（卡拉OK式）
    std::string last_caption_text_;
    lv_obj_t* identity_box_ = nullptr;      // 左上角身份卡片容器
    lv_obj_t* identity_card_img_ = nullptr; // 整张卡片图（网关渲染：头像+名字+关系）
    std::unique_ptr<LvglImage> identity_card_owned_;
    std::string identity_card_url_;
    std::thread identity_card_thread_;
    lv_obj_t* standby_img_ = nullptr;          // 待机页整屏图（网关渲染）
    std::unique_ptr<LvglImage> standby_card_owned_;
    std::string standby_card_url_;
    std::thread standby_card_thread_;
    bool standby_visible_ = true;
    lv_obj_t* activation_popup_ = nullptr;
    lv_obj_t* activation_title_label_ = nullptr;
    lv_obj_t* activation_code_label_ = nullptr;
    esp_timer_handle_t preview_timer_ = nullptr;
    std::unique_ptr<LvglImage> preview_image_cached_ = nullptr;
    bool hide_subtitle_ = false;  // Control whether to hide chat messages/subtitles

    void InitializeLcdThemes();
    void ShowEmotion();
    bool HasConversationContent();  // 正文区当前是否有可显示的文字（待机/对话切换用）
    void DownloadIdentityCard(const std::string& url);
    void DownloadStandbyCard(const std::string& url);
    virtual bool Lock(int timeout_ms = 0) override;
    virtual void Unlock() override;

protected:
    // Add protected constructor
    LcdDisplay(esp_lcd_panel_io_handle_t panel_io, esp_lcd_panel_handle_t panel, int width,
               int height);

public:
    ~LcdDisplay();
    virtual bool SetEmotion(const char* emotion) override;
    virtual void SetChatMessage(const char* role, const char* content) override;
    virtual void SetActivationCode(const char* code, const char* message) override;
    virtual void SetIdentity(const std::string& name, const std::string& relation,
                             const std::string& avatar_url,
                             const std::string& standby_url = "") override;
    virtual void SetStandbyVisible(bool visible) override;
    virtual void SetCaption(const char* text, int progress) override;
    virtual void RemoveChatMessage(const char* role, const char* content) override;
    virtual void ClearChatMessages() override;
    virtual void SetPreviewImage(std::unique_ptr<LvglImage> image) override;
    virtual void SetupUI() override;
    // Add theme switching function
    virtual void SetTheme(Theme* theme) override;

    // Set whether to hide chat messages/subtitles
    virtual void SetHideSubtitle(bool hide) override;
};

// SPI LCD display
class SpiLcdDisplay : public LcdDisplay {
public:
    SpiLcdDisplay(esp_lcd_panel_io_handle_t panel_io, esp_lcd_panel_handle_t panel, int width,
                  int height, int offset_x, int offset_y, bool mirror_x, bool mirror_y,
                  bool swap_xy);
};

// RGB LCD display
class RgbLcdDisplay : public LcdDisplay {
public:
    RgbLcdDisplay(esp_lcd_panel_io_handle_t panel_io, esp_lcd_panel_handle_t panel, int width,
                  int height, int offset_x, int offset_y, bool mirror_x, bool mirror_y,
                  bool swap_xy);
};

// MIPI LCD display
class MipiLcdDisplay : public LcdDisplay {
public:
    MipiLcdDisplay(esp_lcd_panel_io_handle_t panel_io, esp_lcd_panel_handle_t panel, int width,
                   int height, int offset_x, int offset_y, bool mirror_x, bool mirror_y,
                   bool swap_xy);
};

#endif  // LCD_DISPLAY_H
