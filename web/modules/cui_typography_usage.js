/* SPDX-License-Identifier: MIT */
export const notoSansFamily=6,notoSansCondensedFamily=7;

function gradientPaintSnippet(perLine=false){
 return `cui_text_gradient_stop stops[] = {
    {0, {244, 40, 90, 255}}, {1, {30, 90, 250, 255}},
};
cui_text_paint paint = {.kind = CUI_TEXT_PAINT_LINEAR, .${perLine?'y1':'x1'} = 1,
    .anchor = CUI_TEXT_ANCHOR_${perLine?'LINE':'BLOCK'}, .stops = stops, .stop_count = 2};`;
}
export function themeTypographySnippet(family,size,weight,italic,paint,align,lineHeightRatio=0,wrapValue='0',tracking=0){
 const style=`{.family = ${family}, .weight = ${weight}, .italic = ${italic}${tracking?`, .letter_spacing = ${tracking}`:''}}`;
 const alignment='CUI_TEXT_ALIGN_'+(['LEFT','CENTER','RIGHT','START','END'][align]??(paint==='5'?'CENTER':'LEFT'));
 const wrap='CUI_TEXT_WRAP_'+(['WORDS','NONE','ANYWHERE'][wrapValue]??'WORDS');
 const lineHeight=size*(lineHeightRatio||(paint==='5'?1.75:1.25));
 const example=paint==='3'||paint==='4'?mixedDirectionSnippet(paint==='4',size,lineHeight,style,alignment,wrap)
 :paint==='2'?`${gradientPaintSnippet()}
/* Inside a width-constrained row. Add the fixed-width status or action next. */
bool ok = cui_text_ellipsis_painted(ui, cui_id_from(ui, "report-heading"),
    cui_string("WiiW: Build with CUI"),
    (cui_text_ellipsis_options){.width = -1, .font_size = ${size},
        .text_style = ${style}}, paint);`
 :paint==='1'||paint==='5'?`${gradientPaintSnippet(paint==='5')}
/* Inside an active frame and a width-constrained column. */
bool ok = cui_text_paragraph(ui, cui_string("WiiW: Build with CUI"),
    (cui_text_paragraph_options){.font_size = ${size}, .line_height = ${lineHeight},
        .style = ${style}, .wrap = ${wrap},
        .alignment = ${alignment}, .paint = paint});`
 :`cui_theme theme = cui_theme_dark();
cui_begin_box(ui, id, (cui_box){.width = -1});
cui_set_text_defaults_v2(ui, (cui_text_defaults_v2){
    .fields = CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_WEIGHT | CUI_TEXT_DEFAULT_ITALIC |
              CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_LINE_HEIGHT${tracking?' |\n              CUI_TEXT_DEFAULT_LETTER_SPACING':''},
    .style = ${style},
    .font_size = ${size}, .line_height = ${lineHeight}});
cui_label(ui, &theme, cui_string("WiiW: Build with CUI"));
cui_end_box(ui);`;
 if(family===notoSansFamily||family===notoSansCondensedFamily)return `/* In native font setup, register Noto Sans at wdth=${family===notoSansCondensedFamily?75:100}.
   Use cui_text_weight_number(${weight}) for wght.
   Set the application's registered family ID below. See the Typography guide. */\n${example}`;
 return family?`/* Use the family ID registered by your application's text provider. */\n${example}`:example;
}
function mixedDirectionSnippet(gradient,size,lineHeight,style,alignment,wrap){
 return [
  gradient?gradientPaintSnippet():'cui_text_paint paint = {.color = theme.text};',
  '',
  '/* Inside an active frame and a width-constrained column. */',
  'bool ok = cui_text_paragraph(ui,',
  '    cui_string(u8"\\u0645\\u0631\\u0627\\u062C\\u0639\\u0629 CUI release notes and workspace settings"',
  '               u8"\\u2028(123) ??\\n\\u2067\\u0645\\u0631\\u0627\\u062C\\u0639\\u0629\\u2069 Release"',
  '               u8"\\u2028(456) ??"),',
  '    (cui_text_paragraph_options){.font_size = '+size+', .line_height = '+lineHeight+',',
  '        .style = '+style+', .wrap = '+wrap+',',
  '        .alignment = '+alignment+', .paint = paint});',
 ].join('\n');
}
