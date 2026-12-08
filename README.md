# KitLab - чистые WAV из чужих драмкитов

Плагин (VST3 / AU / Standalone) для FL Studio и не только:
1. Перетащи сэмпл в окно (или Load sample).
2. Обрежь (ручки на волне), питч, gain, fade in/out, low/high cut, drive, reverse, normalize.
3. Впиши своё имя (NEW NAME) -> EXPORT WAV. Файл сохраняется с твоим именем,
   без тегов автора/альбома/обложки (в файле только заголовок + аудио).
4. Batch export: выбери много сэмплов, текущие настройки применятся ко всем,
   имена будут ИМЯ_01, ИМЯ_02, ...
По умолчанию файлы сохраняются в ~/Music/KitLab (папку можно сменить кнопкой Folder...).

## Как получить установщик для Mac (без Xcode)
1. Зарегистрируйся на github.com (бесплатно), создай новый репозиторий (Private).
2. Add file -> Upload files: перетащи ВСЮ папку проекта (вместе со скрытой .github).
   В Finder скрытые папки показываются по Cmd+Shift+.
   Если .github не загрузилась: в репозитории Add file -> Create new file,
   имя .github/workflows/build-mac.yml, вставь содержимое BUILD_MAC_WORKFLOW_copy.yml.
3. Вкладка Actions -> "Build KitLab for macOS" -> Run workflow. Ждать ~10-15 минут.
4. Открой завершённый запуск -> внизу Artifacts -> KitLab-macOS (zip) -> скачай, распакуй.
5. Внутри KitLab-Installer.pkg. Он без платной подписи Apple, поэтому:
   правый клик по .pkg -> Открыть -> Открыть
   (или Системные настройки -> Конфиденциальность и безопасность -> "Всё равно открыть").
6. FL Studio: Options -> Manage plugins -> Find installed plugins -> KitLab появится
   в списке (Generators / Instrument). Если не видно - нажми Find plugins ещё раз.

## Если вдруг macOS пишет "повреждён"
Terminal: xattr -dr com.apple.quarantine /Library/Audio/Plug-Ins/VST3/KitLab.vst3
