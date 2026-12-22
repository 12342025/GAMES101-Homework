#include <iostream>
#include <opencv2/opencv.hpp>

#include "global.hpp"
#include "rasterizer.hpp"
#include "Triangle.hpp"
#include "Shader.hpp"
#include "Texture.hpp"
#include "OBJ_Loader.h"

Eigen::Matrix4f get_view_matrix(Eigen::Vector3f eye_pos)
{
    Eigen::Matrix4f view = Eigen::Matrix4f::Identity();

    Eigen::Matrix4f translate;
    translate << 1,0,0,-eye_pos[0],
                 0,1,0,-eye_pos[1],
                 0,0,1,-eye_pos[2],
                 0,0,0,1;

    view = translate*view;

    return view;
}

Eigen::Matrix4f get_model_matrix(float angle)
{
    Eigen::Matrix4f rotation;
    angle = angle * MY_PI / 180.f;
    rotation << cos(angle), 0, sin(angle), 0,
                0, 1, 0, 0,
                -sin(angle), 0, cos(angle), 0,
                0, 0, 0, 1;

    Eigen::Matrix4f scale;
    scale << 2.5, 0, 0, 0,
              0, 2.5, 0, 0,
              0, 0, 2.5, 0,
              0, 0, 0, 1;

    Eigen::Matrix4f translate;
    translate << 1, 0, 0, 0,
            0, 1, 0, 0,
            0, 0, 1, 0,
            0, 0, 0, 1;

    return translate * rotation * scale;
}

Eigen::Matrix4f get_projection_matrix(float eye_fov, float aspect_ratio, float zNear, float zFar)
{
    Eigen::Matrix4f projection = Eigen::Matrix4f::Identity();

    using namespace std;

    float n = -zNear;
    float f = -zFar;

    float rad = eye_fov * MY_PI / 360.0f;

    float t = zNear * tan(rad); // 近裁剪面的半高
    float b = -t;
    float r = t * aspect_ratio;
    float l = -r;

    // 三个矩阵
    // 透视转正交
    Eigen::Matrix4f orthoScale = Eigen::Matrix4f::Identity();
    orthoScale << 2/(r - l), 0, 0, 0, 0, 2 / (t - b), 0, 0, 0, 0, 2 / (n - f), 0, 0, 0, 0, 1;

    // 正交平移
    Eigen::Matrix4f orthoTranslate = Eigen::Matrix4f::Identity();
    orthoTranslate << 1, 0, 0, -(r + l)/ 2, 0, 1, 0, -(t + b)/2, 0, 0, 1, -(n + f) /2, 0, 0, 0, 1;

    // 最后缩放转换为NDC
    Eigen::Matrix4f perspToOrtho = Eigen::Matrix4f::Identity();
    perspToOrtho << n, 0, 0, 0, 0, n, 0, 0, 0, 0, n + f, -n*f, 0, 0, 1, 0;

    projection = orthoScale*orthoTranslate*perspToOrtho;

    return projection;

}

Eigen::Vector3f vertex_shader(const vertex_shader_payload& payload)
{
    return payload.position;
}

Eigen::Vector3f normal_fragment_shader(const fragment_shader_payload& payload)
{
    Eigen::Vector3f return_color = (payload.normal.head<3>().normalized() + Eigen::Vector3f(1.0f, 1.0f, 1.0f)) / 2.f;
    Eigen::Vector3f result;
    result << return_color.x() * 255, return_color.y() * 255, return_color.z() * 255;
    return result;
}

static Eigen::Vector3f reflect(const Eigen::Vector3f& vec, const Eigen::Vector3f& axis)
{
    auto costheta = vec.dot(axis);
    return (2 * costheta * axis - vec).normalized();
}

struct light
{
    Eigen::Vector3f position;
    Eigen::Vector3f intensity;
};

Eigen::Vector3f texture_fragment_shader(const fragment_shader_payload& payload)
{
    Eigen::Vector3f return_color = {0, 0, 0};
    if (payload.texture)
    {
        // TODO: Get the texture value at the texture coordinates of the current fragment
        auto uv_cordinate = payload.tex_coords;
        return_color = payload.texture->getColor(uv_cordinate[0],uv_cordinate[1]);

    }
    Eigen::Vector3f texture_color;
    texture_color << return_color.x(), return_color.y(), return_color.z();

    Eigen::Vector3f ka = Eigen::Vector3f(0.005, 0.005, 0.005);
    Eigen::Vector3f kd = texture_color / 255.f;
    Eigen::Vector3f ks = Eigen::Vector3f(0.7937, 0.7937, 0.7937);

    auto l1 = light{{20, 20, 20}, {500, 500, 500}};
    auto l2 = light{{-20, 20, 0}, {500, 500, 500}};

    std::vector<light> lights = {l1, l2};
    Eigen::Vector3f amb_light_intensity{10, 10, 10};
    Eigen::Vector3f eye_pos{0, 0, 10};

    float p = 150;

    Eigen::Vector3f color = texture_color;
    Eigen::Vector3f point = payload.view_pos;
    Eigen::Vector3f normal = payload.normal;

    Eigen::Vector3f result_color = {0, 0, 0};

    for (auto& light : lights)
    {
        // TODO: For each light source in the code, calculate what the *ambient*, *diffuse*, and *specular* 
        // components are. Then, accumulate that result on the *result_color* object.
        // 漫反射
        Eigen::Vector3f L = light.position - point;
        auto r = L.norm();
        L.normalize();
        auto I = light.intensity;
        // 注意这里的两个向量中的每一个分量的相乘，以及和标量相乘的不同内容
        auto diffuse = kd.cwiseProduct(I/(r * r)) * std::max(0.0f,normal.dot(L));

        // 高光
        auto v = (eye_pos - point).normalized();
        auto h = (v + L) / (v + L).norm();
        auto specular = ks.cwiseProduct((I/(r * r)) * std::pow(std::max(0.0f,normal.dot(h)),p));

        // 环境光 注意这里的光强使用的不是本身的光强的
        Eigen::Vector3f ambient =ka.cwiseProduct(amb_light_intensity);

        result_color = result_color +  diffuse  + specular + ambient / 2;
        

    }

    return result_color * 255.f;
}

Eigen::Vector3f phong_fragment_shader(const fragment_shader_payload& payload)
{
    Eigen::Vector3f ka = Eigen::Vector3f(0.005, 0.005, 0.005);
    Eigen::Vector3f kd = payload.color;
    Eigen::Vector3f ks = Eigen::Vector3f(0.7937, 0.7937, 0.7937);

    auto l1 = light{{20, 20, 20}, {500, 500, 500}};
    auto l2 = light{{-20, 20, 0}, {500, 500, 500}};

    std::vector<light> lights = {l1, l2};
    Eigen::Vector3f amb_light_intensity{10, 10, 10};
    Eigen::Vector3f eye_pos{0, 0, 10};

    float p = 150;

    Eigen::Vector3f color = payload.color;
    Eigen::Vector3f point = payload.view_pos;
    Eigen::Vector3f normal = payload.normal;

    Eigen::Vector3f result_color = {0, 0, 0};
    for (auto& light : lights)
    {
        // TODO: For each light source in the code, calculate what the *ambient*, *diffuse*, and *specular* 
        // components are. Then, accumulate that result on the *result_color* object.
        
        // 漫反射
        Eigen::Vector3f L = light.position - point;
        auto r = L.norm();
        L.normalize();
        auto I = light.intensity;
        // 注意这里的两个向量中的每一个分量的相乘，以及和标量相乘的不同内容
        auto diffuse = kd.cwiseProduct(I/(r * r)) * std::max(0.0f,normal.dot(L));

        // 高光
        auto v = (eye_pos - point).normalized();
        auto h = (v + L) / (v + L).norm();
        auto specular = ks.cwiseProduct((I/(r * r)) * std::pow(std::max(0.0f,normal.dot(h)),p));

        // 环境光 注意这里的光强使用的不是本身的光强的
        auto ambient = ka.cwiseProduct(amb_light_intensity);

        result_color = result_color +  diffuse  + specular + ambient / 2;
        
    }
    
    return result_color * 255.f;
}

// 位置偏移shader
// 相较于bumpshader，这里需要加上位置的偏移
Eigen::Vector3f displacement_fragment_shader(const fragment_shader_payload& payload)
{
    
    Eigen::Vector3f ka = Eigen::Vector3f(0.005, 0.005, 0.005);
    Eigen::Vector3f kd = payload.color;
    Eigen::Vector3f ks = Eigen::Vector3f(0.7937, 0.7937, 0.7937);

    auto l1 = light{{20, 20, 20}, {500, 500, 500}};
    auto l2 = light{{-20, 20, 0}, {500, 500, 500}};

    std::vector<light> lights = {l1, l2};
    Eigen::Vector3f amb_light_intensity{10, 10, 10};
    Eigen::Vector3f eye_pos{0, 0, 10};

    float p = 150;

    Eigen::Vector3f color = payload.color; 
    Eigen::Vector3f point = payload.view_pos;
    Eigen::Vector3f normal = payload.normal;

    float kh = 0.2, kn = 0.1;

    // 这里是构建TBN坐标系，来将当前的凹凸贴图上的法线信息映射在当前坐标系中
    // Let n = normal = (x, y, z)
    auto x = normal[0];
    auto y = normal[1];
    auto z = normal[2];

    // Vector t = (x*y/sqrt(x*x+z*z),sqrt(x*x+z*z),z*y/sqrt(x*x+z*z))
    // Vector b = n cross product t
    // Matrix TBN = [t b n]
    // 计算切线
    Eigen::Vector3f t{x*y/std::sqrt(x*x + z*z),-sqrt(x*x + z*z),z*y/sqrt(x*x + z*z)};
    // 计算副切线
    Eigen::Vector3f b{normal.cross(t)};
    // 构建TBN
    Eigen::Matrix3f TBN;
    TBN.col(0) = t;
    TBN.col(1) = b;
    TBN.col(2) = normal;
    // 获取uv坐标
    auto u = payload.tex_coords[0];
    auto v = payload.tex_coords[1];

    auto texture = payload.texture;

    // 计算在纹理上的颜色来表示这里的高度变换,这里是通过RBA的三个分量的平方之和再开根得到的
    // dU = kh * kn * (h(u+1/w,v)-h(u,v))
    // dV = kh * kn * (h(u,v+1/h)-h(u,v))
    float h0 = texture->getColor(u,v).norm();
    // 计算在uv方向山的两个偏移纹素位置的结果
    float du = kh* kn * (texture->getColor(u + 1.0f/texture->width,v).norm() - h0);
    float dv = kh * kn *(texture->getColor(u,v + 1.0f/ texture->height).norm() - h0);

    // Vector ln = (-dU, -dV, 1)
    // Normal n = normalize(TBN * ln)
    // 得到变换矩阵
    Eigen::Vector3f ln {-du,-dv,1};

    // 得到位置的偏移
    Eigen::Vector3f n = (TBN * ln).normalized();
    Eigen::Vector3f pos = point + kn * normal * h0;


    Eigen::Vector3f result_color = {0, 0, 0};

    for (auto& light : lights)
    {
        // TODO: For each light source in the code, calculate what the *ambient*, *diffuse*, and *specular* 
        // components are. Then, accumulate that result on the *result_color* object.
        
        // 内容类似，但是位置发生了偏移所以要使用偏移之后的位置
        // 漫反射
        Eigen::Vector3f L = light.position - pos;
        float r = L.norm();
        L.normalize();
        auto I = light.intensity;
        // 注意这里的两个向量中的每一个分量的相乘，以及和标量相乘的不同内容
        Eigen::Vector3f diffuse = kd.cwiseProduct(I/(r * r)) * std::max(0.0f,n.dot(L));

        // 高光
        Eigen::Vector3f v = (eye_pos - pos).normalized();
        Eigen::Vector3f h = (v + L) / (v + L).norm();
        Eigen::Vector3f specular = ks.cwiseProduct((I/(r * r)) * std::pow(std::max(0.0f,n.dot(h)),p));

        // 环境光 注意这里的光强使用的不是本身的光强的
        Eigen::Vector3f ambient = ka.cwiseProduct(amb_light_intensity);

        result_color = result_color +  diffuse  + specular + ambient / 2;
        


    }

    return result_color * 255.f;
}

// 使用凹凸贴图来实现法线的变换

Eigen::Vector3f bump_fragment_shader(const fragment_shader_payload& payload)
{
    
    Eigen::Vector3f ka = Eigen::Vector3f(0.005, 0.005, 0.005);
    Eigen::Vector3f kd = payload.color;
    Eigen::Vector3f ks = Eigen::Vector3f(0.7937, 0.7937, 0.7937);

    auto l1 = light{{20, 20, 20}, {500, 500, 500}};
    auto l2 = light{{-20, 20, 0}, {500, 500, 500}};

    std::vector<light> lights = {l1, l2};
    Eigen::Vector3f amb_light_intensity{10, 10, 10};
    Eigen::Vector3f eye_pos{0, 0, 10};

    float p = 150;

    Eigen::Vector3f color = payload.color; 
    Eigen::Vector3f point = payload.view_pos;
    Eigen::Vector3f normal = payload.normal;


    float kh = 0.2, kn = 0.1;

    // TODO: Implement bump mapping here
    // 这里是构建TBN坐标系，来将当前的凹凸贴图上的法线信息映射在当前坐标系中
    // Let n = normal = (x, y, z)
    auto x = normal[0];
    auto y = normal[1];
    auto z = normal[2];

    // Vector t = (x*y/sqrt(x*x+z*z),sqrt(x*x+z*z),z*y/sqrt(x*x+z*z))
    // Vector b = n cross product t
    // Matrix TBN = [t b n]
    // 计算切线
    Eigen::Vector3f t{x*y/std::sqrt(x*x + z*z),-sqrt(x*x + z*z),z*y/sqrt(x*x + z*z)};
    // 计算副切线
    Eigen::Vector3f b{normal.cross(t)};
    // 构建TBN
    Eigen::Matrix3f TBN;
    TBN.col(0) = t;
    TBN.col(1) = b;
    TBN.col(2) = normal;
    // 获取uv坐标
    auto u = payload.tex_coords[0];
    auto v = payload.tex_coords[1];

    auto texture = payload.texture;

    // 计算在纹理上的颜色来表示这里的高度变换,这里是通过RBA的三个分量的平方之和再开根得到的
    // dU = kh * kn * (h(u+1/w,v)-h(u,v))
    // dV = kh * kn * (h(u,v+1/h)-h(u,v))
    float h0 = texture->getColor(u,v).norm();
    // 计算在uv方向山的两个偏移纹素位置的结果
    float du = kh* kn * (texture->getColor(u + 1.0f/texture->width,v).norm() - h0);
    float dv = kh * kn *(texture->getColor(u,v + 1.0f/ texture->height).norm() - h0);

    // Vector ln = (-dU, -dV, 1)
    // Normal n = normalize(TBN * ln)
    // 得到变换矩阵
    Eigen::Vector3f ln {-du,-dv,1};
    Eigen::Vector3f n = (TBN * ln).normalized();
   
    Eigen::Vector3f result_color = {0, 0, 0};
    result_color = n;

    // 暂时不用之类的光照计算的
    // for (auto& light : lights)
    // {
    //     // TODO: For each light source in the code, calculate what the *ambient*, *diffuse*, and *specular* 
    //     // components are. Then, accumulate that result on the *result_color* object.
        
    //     // 漫反射
    //     auto L = light.position - point;
    //     auto r = L.norm();
    //     L.normalize();
    //     auto I = light.intensity;
    //     // 注意这里的两个向量中的每一个分量的相乘，以及和标量相乘的不同内容
    //     auto diffuse = kd.cwiseProduct(I/(r * r)) * std::max(0.0f,n.dot(L));

    //     // 高光
    //     auto v = (eye_pos - point).normalized();
    //     auto h = (v + L) / (v + L).norm();
    //     auto specular = ks.cwiseProduct((I/(r * r)) * std::pow(std::max(0.0f,n.dot(h)),p));

    //     // 环境光 注意这里的光强使用的不是本身的光强的
    //     auto ambient = ka.cwiseProduct(amb_light_intensity);

    //     result_color = result_color +  diffuse  + specular + ambient / 2;
        
    // }
    

    return result_color * 255.f;
}

int main(int argc, const char** argv)
{
    std::vector<Triangle*> TriangleList;

    float angle = 140.0;
    bool command_line = false;

    std::string filename = "output.png";
    objl::Loader Loader;
    std::string obj_path = "./models/spot/";

    // Load .obj File
    bool loadout = Loader.LoadFile(obj_path + "spot_triangulated_good.obj");
    for(auto mesh:Loader.LoadedMeshes)
    {
        for(int i=0;i<mesh.Vertices.size();i+=3)
        {
            Triangle* t = new Triangle();
            for(int j=0;j<3;j++)
            {
                t->setVertex(j,Vector4f(mesh.Vertices[i+j].Position.X,mesh.Vertices[i+j].Position.Y,mesh.Vertices[i+j].Position.Z,1.0));
                t->setNormal(j,Vector3f(mesh.Vertices[i+j].Normal.X,mesh.Vertices[i+j].Normal.Y,mesh.Vertices[i+j].Normal.Z));
                t->setTexCoord(j,Vector2f(mesh.Vertices[i+j].TextureCoordinate.X, mesh.Vertices[i+j].TextureCoordinate.Y));
            }
            TriangleList.push_back(t);
        }
    }
    std::cout << "Model loaded: " << loadout << std::endl;
    std::cout << "Triangle count: "<< TriangleList.size() << std::endl;
    rst::rasterizer r(700, 700);

    auto texture_path = "hmap.jpg";
    r.set_texture(Texture(obj_path + texture_path));

    std::function<Eigen::Vector3f(fragment_shader_payload)> active_shader = phong_fragment_shader;

    if (argc >= 2)
    {
        command_line = true;
        filename = std::string(argv[1]);

        if (argc == 3 && std::string(argv[2]) == "texture")
        {
            std::cout << "Rasterizing using the texture shader\n";
            active_shader = texture_fragment_shader;
            texture_path = "spot_texture.png";
            r.set_texture(Texture(obj_path + texture_path));
        }
        else if (argc == 3 && std::string(argv[2]) == "normal")
        {
            std::cout << "Rasterizing using the normal shader\n";
            active_shader = normal_fragment_shader;
        }
        else if (argc == 3 && std::string(argv[2]) == "phong")
        {
            std::cout << "Rasterizing using the phong shader\n";
            active_shader = phong_fragment_shader;
        }
        else if (argc == 3 && std::string(argv[2]) == "bump")
        {
            std::cout << "Rasterizing using the bump shader\n";
            active_shader = bump_fragment_shader;
        }
        else if (argc == 3 && std::string(argv[2]) == "displacement")
        {
            std::cout << "Rasterizing using the bump shader\n";
            active_shader = displacement_fragment_shader;
        }
    }

    Eigen::Vector3f eye_pos = {0,0,10};

    r.set_vertex_shader(vertex_shader);
    r.set_fragment_shader(active_shader);

    int key = 0;
    int frame_count = 0;

    if (command_line)
    {
        r.clear(rst::Buffers::Color | rst::Buffers::Depth);
        r.set_model(get_model_matrix(angle));
        r.set_view(get_view_matrix(eye_pos));
        r.set_projection(get_projection_matrix(45.0, 1, 0.1, 50));

        r.draw(TriangleList);
        cv::Mat image(700, 700, CV_32FC3, r.frame_buffer().data());
        image.convertTo(image, CV_8UC3, 1.0f);
        cv::cvtColor(image, image, cv::COLOR_RGB2BGR);

        cv::imwrite(filename, image);

        return 0;
    }


        // 提前加载两种纹理，避免每次渲染都读取文件
        Texture height_texture(obj_path + "hmap.jpg");
        Texture color_texture(obj_path + "spot_texture.png");

    // 定义 Shader 函数类型
    using ShaderFunc =
        std::function<Eigen::Vector3f(fragment_shader_payload)>;

    // 保存所有 Shader
    std::vector<std::pair<std::string, ShaderFunc>> shaders = {
        {"Normal", normal_fragment_shader},
        {"Phong", phong_fragment_shader},
        {"Texture", texture_fragment_shader},
        {"Bump", bump_fragment_shader},
        {"Displacement", displacement_fragment_shader}
    };

    // 创建可调整大小的窗口
    cv::namedWindow("Shader Comparison", cv::WINDOW_NORMAL);
    cv::resizeWindow("Shader Comparison", 1200, 800);

    cv::Mat loading = cv::Mat::zeros(800, 1200, CV_8UC3);

    cv::putText(
        loading,
        "Rendering shaders, please wait...",
        cv::Point(200, 400),
        cv::FONT_HERSHEY_SIMPLEX,
        1.2,
        cv::Scalar(255, 255, 255),
        2
    );

    cv::imshow("Shader Comparison", loading);
    cv::waitKey(1);

    bool need_update = true;
    cv::Mat combined;

    while (key != 27)
    {
        if (need_update)
        {
            std::vector<cv::Mat> images;

            // 依次渲染五种 Shader
            for (auto& shader : shaders)
            {
                // 1. 切换 Shader
                r.set_fragment_shader(shader.second);

                // 2. 切换对应的纹理
                if (shader.first == "Texture")
                    r.set_texture(color_texture);
                else
                    r.set_texture(height_texture);

                // 3. 清空缓冲区
                r.clear(rst::Buffers::Color |
                        rst::Buffers::Depth);

                // 4. 设置 MVP 矩阵
                r.set_model(get_model_matrix(angle));
                r.set_view(get_view_matrix(eye_pos));
                r.set_projection(
                    get_projection_matrix(45.0, 1, 0.1, 50)
                );

                // 5. 执行光栅化
                // 5. 执行光栅化
                std::cout << "Start rendering: "
                        << shader.first << std::endl;

                r.draw(TriangleList);

                std::cout << "Finish rendering: "
                        << shader.first << std::endl;

                // 6. 获取渲染结果
                cv::Mat image(
                    700, 700, CV_32FC3,
                    r.frame_buffer().data()
                );

                image.convertTo(image, CV_8UC3, 1.0f);
                cv::cvtColor(image, image, cv::COLOR_RGB2BGR);

                // 7. 保存独立的渲染图片
                cv::imwrite(shader.first + ".png", image);

                // 8. 缩小图片，方便拼接显示
                cv::resize(image, image, cv::Size(400, 400));

                // 9. 添加 Shader 名称
                cv::putText(
                    image,
                    shader.first,
                    cv::Point(15, 30),
                    cv::FONT_HERSHEY_SIMPLEX,
                    0.8,
                    cv::Scalar(255, 255, 255),
                    2
                );

                // 保存独立的图像数据
                images.push_back(image.clone());
            }

            // 第六个位置用于显示操作说明
            cv::Mat info = cv::Mat::zeros(400, 400, CV_8UC3);

            cv::putText(
                info, "A / D : Rotate",
                cv::Point(40, 150),
                cv::FONT_HERSHEY_SIMPLEX,
                0.8, cv::Scalar(255, 255, 255), 2
            );

            cv::putText(
                info, "ESC : Exit",
                cv::Point(40, 200),
                cv::FONT_HERSHEY_SIMPLEX,
                0.8, cv::Scalar(255, 255, 255), 2
            );

            images.push_back(info);

            // 水平拼接两行图片
            cv::Mat row1, row2;

            cv::hconcat(
                std::vector<cv::Mat>{
                    images[0], images[1], images[2]
                },
                row1
            );

            cv::hconcat(
                std::vector<cv::Mat>{
                    images[3], images[4], images[5]
                },
                row2
            );

            // 垂直拼接两行
            cv::vconcat(row1, row2, combined);

            cv::imshow("Shader Comparison", combined);

            // 保存总览图片
            cv::imwrite("comparison.png", combined);

            need_update = false;
        }

        key = cv::waitKey(30);

        if (key == 'a')
        {
            angle -= 5.0f;
            need_update = true;
        }
        else if (key == 'd')
        {
            angle += 5.0f;
            need_update = true;
        }

        // 支持点击窗口关闭按钮退出
        if (cv::getWindowProperty(
                "Shader Comparison",
                cv::WND_PROP_VISIBLE) < 1)
        {
            break;
        }
    }

    cv::destroyAllWindows();

    for (auto triangle : TriangleList)
    {
        delete triangle;
    }

    return 0;
}
