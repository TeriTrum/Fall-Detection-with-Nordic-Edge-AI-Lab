# Fall recognition with Nordic Edge AI Lab and BMI270
> Đây là dự án về phát hiện ngã bằng cảm biến BMI270 có model được train bằng Nordic Edge AI Lab và bao gồm việc giải nén âm thanh bằng thuật toán AMRNB và phát âm thanh ra loa khi phát hiện ngã
## Folder python_src
- Nội dung file amr_to_array_16k.py
  - Chuyển file .amr về file header chứa mảng đã encode
  - Cách dùng: 'python amr_to_array_16k.py input.amr output.h [ten_mang]'
## Folder amrwb_lib
- Folder này chứa các thư viện decode mảng âm thanh đã encode
## Folder nrf_ai_generated
- Folder này chứa model được train ở web (https://app.lab.nordicsemi.com/#/solutions)
- Documentation: (https://docs.nordicsemi.com/r/bundle/edge-ai-lab/page/index.html/overview)
- Quick start guide: (https://nrfconnectdocs.nordicsemi.com/addons/addon-edge-ai/latest/quick_start.html)